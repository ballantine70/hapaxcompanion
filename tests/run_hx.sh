#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Renders the Hapax companion screens on the host to build/hx/*.ppm (run from the repo root, after one firmware build:
# it needs build/gen).
set -e
mkdir -p build/hx
cc -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Ifirmware/bsp/chip -Ifirmware/bsp/hal -Ifirmware/bsp/boards/fm1 \
   -o build/hx/hx_render tests/hx_render.c -lm
build/hx/hx_render build/hx
