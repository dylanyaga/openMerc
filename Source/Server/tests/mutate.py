#!/usr/bin/env python3
# This file is part of 'Mercenaries of Astonia v2'
# Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
# All rights reserved.
#
# openMerc, the 2026 modernization: Dylan Yaga.
# If you use this version, please credit both: "based on the Mercenaries
# of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
# Non-commercial use only, as the original licence asks.

"""Mutation check of a characterisation test: Source/tools/mutate.py --program server.

The tool is shared with the client (its docstring says how it works). Run
from Source/Server, files relative to it:
  tests/mutate.py --tc 'characterize: generic NPCs*' src/game/npc/driver.cpp
  tests/mutate.py --tc '...' --function 'GenericBrain::high' --per-function 30 src/game/npc/driver.cpp
  tests/mutate.py --tc '...' --only src/game/foo.cpp:120:8,... src/game/foo.cpp   (rerun some)
"""
import os
import sys

TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools', 'mutate.py')
os.execv(sys.executable, [sys.executable, TOOL, '--program', 'server'] + sys.argv[1:])
