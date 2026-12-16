# SPDX-License-Identifier: GPL-3.0-only
# Virtual On: Cyber Troopers (Sega Saturn) on satrecomp. The rules are the toolkit's (satrecomp/build.mk).
# local.mk (not in git) can say where your disc image is:  DISC = /path/to/Virtual On - Cyber Troopers (USA).cue
# Without make (plain Windows), tools/dev.py does the same steps.
GAME ?= virtualon
SR ?= satrecomp
-include local.mk
include $(SR)/build.mk
