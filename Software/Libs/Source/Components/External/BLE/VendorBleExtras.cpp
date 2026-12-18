/**
 ******************************************************************************
 * @file    VendorBleExtras.cpp
 * @brief   Wrappers for BlueNRG-2 ACI commands the vendor library does not export.
 ******************************************************************************
 * See VendorBleExtras.h.
 ******************************************************************************
 */

#include "VendorBleExtras.h"

extern "C" {

// ST BlueNRG-1/2 host library (libuna_vendor.a, st_ble.o), globalized.
extern una_ble_status aci_gatt_add_char_desc(uint16_t Service_Handle,
        uint16_t Char_Handle, uint8_t Char_Desc_Uuid_Type, una_ble_uuid *Char_Desc_Uuid,
        uint8_t Char_Desc_Value_Max_Len, uint8_t Char_Desc_Value_Length,
        uint8_t Char_Desc_Value[], uint8_t Security_Permissions,
        uint8_t Access_Permissions, uint8_t GATT_Evt_Mask, uint8_t Enc_Key_Size,
        uint8_t Is_Variable, uint16_t *Char_Desc_Handle);

extern una_ble_status aci_gatt_del_service(uint16_t Serv_Handle);

una_ble_status una_ble_gatt_add_char_desc(uint16_t service_handle,
        uint16_t char_handle, uint8_t desc_uuid_type, una_ble_uuid *desc_uuid,
        uint8_t value_max_len, uint8_t value_len, uint8_t value[],
        uint8_t security_permissions, uint8_t access_permissions,
        uint8_t gatt_evt_mask, uint8_t enc_key_size, uint8_t is_variable,
        uint16_t *desc_handle)
{
    return aci_gatt_add_char_desc(service_handle, char_handle, desc_uuid_type,
            desc_uuid, value_max_len, value_len, value, security_permissions,
            access_permissions, gatt_evt_mask, enc_key_size, is_variable,
            desc_handle);
}

una_ble_status una_ble_gatt_del_service(uint16_t service_handle)
{
    return aci_gatt_del_service(service_handle);
}

} // extern "C"
