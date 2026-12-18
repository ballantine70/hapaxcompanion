#!/bin/sh
# Build the Hapax companion firmware: six parts, without the SLICE engine and the USB serial console (RAM).
# Needs JIELI_TOOLCHAIN and AC79_SDK as build.sh does (see BUILDING.md).
FELUCCA_SLICE=0 FELUCCA_CDC=0 exec "$(dirname "$0")/build.sh" "$@"
