"""python -m vision.zincir <tarif>: the same as the command vision_zinciri."""

import sys

from vision.zincir.ana import main

# the guard matters: a detector or block-check process (multiprocessing, spawn) imports this
# module again as __mp_main__, and must not start a chain of its own
if __name__ == "__main__":
    sys.exit(main())
