#!/usr/bin/env bash

set -e

echo "Converting to uf2"
python3 uf2conv.py -c -f 0xADA52840 ./build/nRF_GPS_NEO_6_Display/zephyr/zephyr.hex -o binary.uf2
echo "Finished"