"""Hailo duman testi (yalnızca Pi): cihaz açılır, varsayılan HEF yüklenir, sıfır kareyle
çıkarım yapılır ve çıktı NMS ayrıştırıcısından geçirilir. Kamera kullanılmaz.

- ``hailo_platform`` yoksa (CI, laptop) modül atlanır.
- Varsayılan HEF (``config/tespit/pi.yaml``'daki seçili model) yoksa ya da sha256'sı
  tutmuyorsa test FAIL verir; mesajda indirme adresi ve ``wget``/``sha256sum`` komutları
  yazar (spec madde 10: deploy, modelin eksik olduğunu göstermeli).
- Hailo cihazı başka bir süreçte açıksa (ör. tespit servisi çalışıyor) sebebi yazılarak
  atlanır.
"""

from pathlib import Path

import numpy as np
import pytest

from vision.insan_tespiti import TESPIT_SERVISI
from vision.letterbox import MODEL_GIRIS_BOYUTU
from vision.pi_donanim import HailoHatasi, hailo_ac
from vision.tespit_ayarlari import COCO_SINIF_SAYISI, HefHatasi, ayarlari_yukle, hef_dogrula
from vision.yolo_nms import nms_ayristir

pytest.importorskip("hailo_platform", reason="hailo_platform yok (CI/laptop); Pi'de çalışır")

AYAR_DOSYASI = Path(__file__).resolve().parents[1] / "config" / "tespit" / "pi.yaml"


def test_hailo_sifir_kareyle_cikarim_ve_nms_ayristirma():
    ayarlar = ayarlari_yukle(AYAR_DOSYASI)
    model = ayarlar.model.etkin_model()
    try:
        hef_dogrula(model)
    except HefHatasi as hata:
        pytest.fail(f"Varsayılan HEF kullanılamıyor:\n{hata}", pytrace=False)

    try:
        hailo = hailo_ac(model)
    except HailoHatasi as hata:
        if hata.mesgul:
            pytest.skip(
                f"Hailo cihazı başka bir süreçte açık (ör. {TESPIT_SERVISI} servisi; "
                f"durdurmak için: systemctl --user stop {TESPIT_SERVISI}): {hata}"
            )
        raise
    try:
        giris = np.zeros((MODEL_GIRIS_BOYUTU, MODEL_GIRIS_BOYUTU, 3), dtype=np.uint8)
        cikti = hailo.cikar(giris)
        tespitler = nms_ayristir(cikti, ayarlar.tespit.sinif, ayarlar.tespit.esik)
    finally:
        hailo.kapat()

    assert len(cikti) == COCO_SINIF_SAYISI
    assert tespitler.ndim == 2 and tespitler.shape[1] == 5
