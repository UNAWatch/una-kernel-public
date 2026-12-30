#!/bin/bash
# Make two BlueNRG-2 ACI commands in libuna_vendor.a callable by the kernel.
#
# The library has ST's aci_gatt_add_char_desc and aci_gatt_del_service as local
# symbols; the HID remote needs them (a Report Reference descriptor, and taking
# an optional service out again when the BLE chip runs out of room). This turns
# them global in place. Running it twice is harmless.
#
# Needs arm-none-eabi-objcopy on PATH (STM32CubeIDE's GNU tools).
set -e
cd "$(dirname "$0")/lib"
arm-none-eabi-objcopy \
    --globalize-symbol=aci_gatt_add_char_desc \
    --globalize-symbol=aci_gatt_del_service \
    libuna_vendor.a libuna_vendor.a.tmp
mv libuna_vendor.a.tmp libuna_vendor.a
arm-none-eabi-nm -g libuna_vendor.a | grep -E " T aci_gatt_(add_char_desc|del_service)$"
