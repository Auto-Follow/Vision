"""The Vision chain (m12): frame -> detection -> target selection -> pixel to direction -> AF_LOS.

The same code runs on the laptop (simulation) and on the Raspberry Pi 5 (real flight); the only
difference is the profile (``config/profil/sim.yaml`` | ``config/profil/pi.yaml``). Every link of
the chain is a block chosen by a trial recipe (``config/tarifler/<ad>.yaml``). Start it with
``vision_zinciri <tarif>``; change a running chain with ``vision_ayar <ad> <deger>``.

The names of the contract (Kare, Kutu, algila, sec, piksel_to_yon, the recipe keys) are Turkish,
as the spec and the team's own block files use them; comments are English.

Axes, units, the message format and the ports are assumptions (to be updated when the shared specs
m03/m05 are written): see "Varsayimlar" in ``agent-os/specs/2026-11-24-m12-vision-zinciri/spec.md``.
"""
