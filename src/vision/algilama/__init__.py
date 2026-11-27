"""Person detection with a model file (m08): the YOLOv8 output decode, the ONNX file's own
information, the OpenCV DNN + ONNX detector (default) and the optional Ultralytics + .pt one, and
the check a model file goes through before the chain takes it ("Model yükle")."""


class ModelError(ValueError):
    """A model file that cannot be used; the message is Turkish (shown to the user).

    siniflar: for an unclear class (s2's Ö5), what the interface can offer to choose from: the
    class names when the file has them, else the number of classes; None otherwise.
    """

    def __init__(self, mesaj: str, siniflar: list[str] | int | None = None) -> None:
        super().__init__(mesaj)
        self.siniflar = siniflar
