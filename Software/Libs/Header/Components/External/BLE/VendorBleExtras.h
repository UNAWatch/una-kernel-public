/**
 ******************************************************************************
 * @file    VendorBleExtras.h
 * @brief   BlueNRG-2 ACI commands the vendor library has but does not export.
 ******************************************************************************
 *
 * libuna_vendor.a contains ST's aci_gatt_add_char_desc and aci_gatt_del_service
 * as local symbols. This branch makes them global with
 *
 *   arm-none-eabi-objcopy --globalize-symbol=aci_gatt_add_char_desc \
 *                         --globalize-symbol=aci_gatt_del_service libuna_vendor.a
 *
 * (Software/ThirdParty/VendorLib/globalize-extras.sh). Both keep ST's BlueNRG-1/2
 * signatures (opcodes 0xFD05 and 0xFD08). In an upstream build UNA would export
 * them from the library as una_ble_gatt_add_char_desc / una_ble_gatt_del_service
 * and these wrappers would go.
 ******************************************************************************
 */

#ifndef VENDOR_BLE_EXTRAS_H
#define VENDOR_BLE_EXTRAS_H

#include "una_ble.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Access permission for a read-only attribute (ST ATTR_ACCESS_READ_ONLY)
#define UNA_BLE_ATTR_ACCESS_READ_ONLY   0x01

/// aci_gatt_add_char_desc: add a descriptor to a characteristic.
una_ble_status una_ble_gatt_add_char_desc(uint16_t service_handle,
        uint16_t char_handle, uint8_t desc_uuid_type, una_ble_uuid *desc_uuid,
        uint8_t value_max_len, uint8_t value_len, uint8_t value[],
        uint8_t security_permissions, uint8_t access_permissions,
        uint8_t gatt_evt_mask, uint8_t enc_key_size, uint8_t is_variable,
        uint16_t *desc_handle);

/// aci_gatt_del_service: remove a service and everything in it.
una_ble_status una_ble_gatt_del_service(uint16_t service_handle);

#ifdef __cplusplus
}
#endif

#endif /* VENDOR_BLE_EXTRAS_H */
