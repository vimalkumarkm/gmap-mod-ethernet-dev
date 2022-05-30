/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

/**********************************************************
* Include files
**********************************************************/

#include <string.h>

#include "gmap_eth_dev_priv.h"
#include "gmap_eth_dev_dhcp_lease.h"
#include <ctype.h>
#include <debug/sahtrace.h>
#include <amxb/amxb_types.h>
#include <amxb/amxb.h>
#include <arpa/inet.h>
#include <v4v6option.h>

/**********************************************************
* Macro definitions
**********************************************************/

#define MAC_MAX_LENGTH 18 // 6*2(chars) + 5(:) + 1(/0)
#define IP_MAX_LENGTH 16  // 4*3(chars) + 3(.) + 1(/0)

#define IP_DHCP_LEASE_NOTIFICATION "notification"
#define IP_DHCP_LEASE_NEW "lease:new"
#define IP_DHCP_LEASE_REMOVE "lease:remove"
#define IP_DHCP_LEASE_OPTIONS_REQUEST "options_request"

#define GMAP_DISCOVERY_SOURCE_NAME_DHCP "dhcp"
#define GMAP_DISCOVERY_SOURCE_IPADDRESS_DHCP "DHCP"
#define GMAP_DISCOVERY_SOURCE_CREATION_DHCP "dhcp"
#define GMAP_DISCOVERY_SOURCE_USER_CLASS_ID "UserClassID"
#define GMAP_TAG_MANAGEABLE "manageable"

//names to use, when searching in the lease msg
#define IP_DHCP_LEASE_OPTION_IP "ip"
#define IP_DHCP_LEASE_OPTION_MAC "mac"
#define IP_DHCP_LEASE_OPTION_NAME "name"
#define IP_DHCP_LEASE_OPTION_TAG "tag"
#define IP_DHCP_LEASE_OPTION_VALUE "value"
#define IP_DHCP_LEASE_OPTION_RAW "raw"
#define IP_DHCP_LEASE_OPTION_OUI "OUI"
#define IP_DHCP_LEASE_OPTION_SERIAL_NUMBER "serialnumber"
#define IP_DHCP_LEASE_OPTION_PRODUCT_CLASS "productclass"
#define IP_DHCP_LEASE_OPTION_125_DATA "Data"
#define IP_DHCP_LEASE_OPTION_125_SUB_DATA "Data"
#define IP_DHCP_LEASE_OPTION_125_CODE "Code"
#define IP_DHCP_LEASE_OPTION_61_CLIENTIDENTIFIER "ClientIdentifier"

//names to use in our datamodel for Devices.Device.x
#define IP_DHCP_PARAMETER_ID_VALUE "Id"
#define IP_DHCP_PARAMETER_IP_ADDRESS_VALUE "IPAddress"
#define IP_DHCP_PARAMETER_PARAMETER_LIST "DHCPOption55"
#define IP_DHCP_PARAMETER_VENDOR_CLASS_ID "VendorClassID"
#define IP_DHCP_PARAMETER_CLIENT_ID "ClientID"
#define IP_DHCP_PARAMETER_USER_CLASS_ID "UserClassID"
#define IP_DHCP_PARAMETER_VENDOR_SPECIFIC_INFORMATION_SERIAL "SerialNumber"
#define IP_DHCP_PARAMETER_VENDOR_SPECIFIC_INFORMATION_PRODUCTCLASS "ProductClass"
#define IP_DHCP_PARAMETER_VENDOR_SPECIFIC_INFORMATION_OUI "OUI"
#define IP_DHCP_PARAMETER_OPTION_LAYER2INTERFACE "Layer2Interface"
#define IP_DHCP_PARAMETER_OPTION_INTERFACE_NAME "InterfaceName"
#define IP_DHCP_PARAMETER_OPTION_PHYSADDRESS "PhysAddress"
#define IP_DHCP_PARAMETER_OPTION_RESERVED "Reserved"

#ifndef when_str_empty_status
#define when_str_empty_status(x, l, c) if((x) == NULL || (x)[0] == '\0') { c; goto l; }
#endif

#ifndef when_null_status
#define when_null_status(x, l, c) if((x) == NULL) { c; goto l; }
#endif

/**********************************************************
* Type definitions
**********************************************************/

typedef struct lease_info {
    char mac_value[MAC_MAX_LENGTH];
    amxc_string_t* mac_value_key;
    char ip_value[IP_MAX_LENGTH];
    char identifier[MAC_MAX_LENGTH];
    amxc_string_t* identifier_key;
    bool is_wifi_bridge;
    amxc_string_t* client_id_value;
    bool active;
    bool reserved;
    amxc_string_t* friendly_name;
    uint32_t family;
    bool reserved_value_changed;

} lease_info_t;

enum dhcp_options
{
    DHCP_OPTION_PARAMETER_LIST = 55,
    DHCP_OPTION_VENDOR_CLASS_ID = 60,
    DHCP_OPTION_CLIENT_ID = 61,
    DHCP_OPTION_USER_CLASS_ID = 77,
    DHCP_OPTION_VENDOR_SPECIFIC_INFORMATION = 125,
};

enum option_125_codes
{
    OPTION_125_CODE_OUI = 1,
    OPTION_125_CODE_SERIAL = 2,
    OPTION_125_CODE_PRODUCTCLASS = 3,
};

/**********************************************************
* Function Prototypes
**********************************************************/

static void str_to_upper(char* cstr);
static amxd_status_t ip_wifi_br_check_dhcp_lease(lease_info_t* lease_info);

static void ip_dhcp_option_vendor_specific(amxc_var_t* lease_options, const amxc_var_t* value_var);
static amxd_status_t set_info_device_based_upon_options(const lease_info_t* lease_info, const amxc_var_t* lease_options);
static amxd_status_t set_info_device(const lease_info_t* lease_info, amxc_var_t* lease_options);
static amxd_status_t add_ip_addr_object(const lease_info_t* lease_info);
static amxd_status_t get_default_info_lease(const amxc_var_t* lease, lease_info_t* lease_info);
static amxd_status_t get_previous_device_info(lease_info_t* lease_info, amxc_var_t* device);
static amxd_status_t setup_gmap_device(const lease_info_t* lease_info, const amxc_var_t* old_device);
static amxd_status_t get_basic_info_from_lease(const amxc_var_t* lease, lease_info_t* lease_info);
static amxd_status_t get_info_single_option(uint32_t key_var, const char* raw_var, const lease_info_t* lease_info, amxc_var_t* lease_options);
static amxd_status_t get_options_from_lease(const amxc_var_t* lease, const lease_info_t* lease_info, amxc_var_t* lease_options);
static amxd_status_t handle_dhcp_lease_msg_new(const amxc_var_t* lease_new, lease_info_t* lease_info);
static amxd_status_t get_reserved_info_from_device(const amxc_var_t* device_param, bool* reserved);

/**********************************************************
* Functions
**********************************************************/

static void str_to_upper(char* const cstr) {
    if(cstr && *cstr) {
        char* str = cstr;
        for(; *str; str++) {
            *str = toupper(*str);
        }
    }
}

static amxd_status_t ip_wifi_br_check_dhcp_lease(lease_info_t* lease_info) {

    // select MAC address. This is either the physAddress or part of the client id.
    // Only use client id when:
    //          1. The client id starts with 01:
    //          2. The part behind the 01: is exactly the length of a MAC address (XX:XX:XX:XX:XX:XX)
    //          3. The client id mac part is different from the physaddress

    amxd_status_t status = amxd_status_unknown_error;
    char* valid_key = NULL;

    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_str_empty_status(lease_info->mac_value, exit, status = amxd_status_parameter_not_found);

    if((amxc_string_text_length(lease_info->client_id_value) >= (MAC_MAX_LENGTH + 2)) && (amxc_string_search(lease_info->client_id_value, "01:", 0) == 0)) {
        strncpy(lease_info->identifier, amxc_string_get(lease_info->client_id_value, 3), MAC_MAX_LENGTH - 1);//can be bigger then MAC_MAX_LENGTH -> manually set /0
    } else {
        strncpy(lease_info->identifier, lease_info->mac_value, MAC_MAX_LENGTH);
    }
    lease_info->identifier[MAC_MAX_LENGTH - 1] = '\0';

    lease_info->is_wifi_bridge = (strncmp(lease_info->identifier, lease_info->mac_value, MAC_MAX_LENGTH) != 0);
    if(lease_info->is_wifi_bridge) {
        SAH_TRACEZ_INFO(ME_DHCP, "Wifi bridge detected MAC address = %s (device MAC = %s)", lease_info->mac_value, lease_info->identifier);
    }

    valid_key = gmap_create_valid_object_name(lease_info->identifier);
    if(!valid_key) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to get a valid key");
        goto exit;
    }
    amxc_string_append(lease_info->identifier_key, valid_key, strlen(valid_key));

    status = amxd_status_ok;
exit:
    free(valid_key);
    return status;
}

// handle option 125
static void ip_dhcp_option_vendor_specific(amxc_var_t* lease_options, const amxc_var_t* value_var) {
    const amxc_llist_t* list = amxc_var_constcast(amxc_llist_t, value_var);
    const char* oui = NULL;
    const char* serial = NULL;
    const char* productClass = NULL;

    amxc_llist_for_each(it, list) {
        const amxc_htable_t* map = amxc_var_constcast(amxc_htable_t, amxc_var_from_llist_it(it));

        amxc_htable_it_t* hit = amxc_htable_get(map, IP_DHCP_LEASE_OPTION_125_DATA);
        if(hit == NULL) {
            continue;
        }
        amxc_var_t* data = amxc_htable_it_get_data(hit, amxc_var_t, hit);
        const amxc_llist_t* sub_list = amxc_var_constcast(amxc_llist_t, data);

        //go over all hashtables in list with name data
        amxc_llist_for_each(it2, sub_list) {
            const amxc_htable_t* sub_map = amxc_var_constcast(amxc_htable_t, amxc_var_from_llist_it(it2));

            amxc_htable_it_t* hit2 = amxc_htable_get(sub_map, IP_DHCP_LEASE_OPTION_125_CODE);
            if(hit2 == NULL) {
                continue;
            }
            amxc_var_t* data_hit2 = amxc_htable_it_get_data(hit2, amxc_var_t, hit);
            uint32_t code = amxc_var_constcast(uint8_t, data_hit2);

            hit2 = amxc_htable_get(sub_map, IP_DHCP_LEASE_OPTION_125_SUB_DATA);
            data_hit2 = amxc_htable_it_get_data(hit2, amxc_var_t, hit);

            switch(code) {
            case OPTION_125_CODE_OUI:
                oui = amxc_var_constcast(cstring_t, data_hit2);
                break;
            case OPTION_125_CODE_SERIAL:
                serial = amxc_var_constcast(cstring_t, data_hit2);
                break;
            case OPTION_125_CODE_PRODUCTCLASS:
                productClass = amxc_var_constcast(cstring_t, data_hit2);
                break;
            }
        }
    }

    amxc_var_add_key(cstring_t, lease_options, IP_DHCP_LEASE_OPTION_OUI, (oui ? oui : ""));
    amxc_var_add_key(cstring_t, lease_options, IP_DHCP_LEASE_OPTION_SERIAL_NUMBER, (serial ? serial : ""));
    amxc_var_add_key(cstring_t, lease_options, IP_DHCP_LEASE_OPTION_PRODUCT_CLASS, (productClass ? productClass : ""));
}

static amxd_status_t get_info_single_option(uint32_t key_var, const char* raw_var, const lease_info_t* lease_info, amxc_var_t* lease_options) {
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* parsed_lease_info = NULL;
    uint32_t length = 0;
    unsigned char* data_to_send_bin = NULL;
    char* name = NULL;
    amxc_var_t* value_placeholder = NULL;

    amxc_var_new(&parsed_lease_info);

    when_null_status(lease_options, exit, status = amxd_status_parameter_not_found);
    when_null_status(raw_var, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);

    //parse raw data
    data_to_send_bin = dhcpoption_option_convert2bin(raw_var, &length);
    dhcpoption_v4parse(parsed_lease_info, key_var, length, data_to_send_bin);
    free(data_to_send_bin);

    if(amxc_var_is_null(parsed_lease_info) == true) {
        status = amxd_status_invalid_value;
        goto exit;
    }

    switch(key_var) {
    case DHCP_OPTION_PARAMETER_LIST:// option 55
        value_placeholder = amxc_var_add_key(amxc_llist_t, lease_options, IP_DHCP_PARAMETER_PARAMETER_LIST, NULL);
        amxc_var_move(value_placeholder, parsed_lease_info);
        SAH_TRACEZ_INFO(ME_DHCP, "Add option (%i)", key_var);
        break;
    case DHCP_OPTION_VENDOR_CLASS_ID:// option 60
        value_placeholder = amxc_var_add_key(amxc_llist_t, lease_options, IP_DHCP_PARAMETER_VENDOR_CLASS_ID, NULL);
        amxc_var_move(value_placeholder, parsed_lease_info);
        SAH_TRACEZ_INFO(ME_DHCP, "Add option (%i)", key_var);
        break;
    case DHCP_OPTION_CLIENT_ID:// option 61
        value_placeholder = GET_ARG(parsed_lease_info, IP_DHCP_LEASE_OPTION_61_CLIENTIDENTIFIER);
        name = amxc_var_dyncast(cstring_t, value_placeholder);
        if(name == NULL) {
            status = amxd_status_parameter_not_found;
            goto exit;
        }
        str_to_upper(name);
        amxc_string_append(lease_info->client_id_value, name, strlen(name));
        amxc_var_add_key(cstring_t, lease_options, IP_DHCP_PARAMETER_CLIENT_ID, name);
        SAH_TRACEZ_INFO(ME_DHCP, "Add option (%i)", key_var);
        free(name);
        break;
    case DHCP_OPTION_USER_CLASS_ID:// option 77

        value_placeholder = amxc_var_add_key(amxc_llist_t, lease_options, IP_DHCP_PARAMETER_USER_CLASS_ID, NULL);
        amxc_var_move(value_placeholder, parsed_lease_info);
        SAH_TRACEZ_INFO(ME_DHCP, "Add option (%i)", key_var);
        break;
    case DHCP_OPTION_VENDOR_SPECIFIC_INFORMATION:// option 125
        ip_dhcp_option_vendor_specific(lease_options, parsed_lease_info);
        SAH_TRACEZ_INFO(ME_DHCP, "Add option (%i)", key_var);
        break;
    default:
        break;
    }
    status = amxd_status_ok;
exit:
    amxc_var_delete(&parsed_lease_info);
    return status;
}

static amxd_status_t get_options_from_lease(const amxc_var_t* lease, const lease_info_t* lease_info, amxc_var_t* lease_options) {
    amxd_status_t status = amxd_status_unknown_error;
    const amxc_htable_t* ht_params = NULL;
    amxc_var_t* options_var = amxc_var_get_key(lease, IP_DHCP_LEASE_OPTIONS_REQUEST, AMXC_VAR_FLAG_DEFAULT);
    const cstring_t key_name = NULL;
    uint32_t key_var = 0;
    const char* raw_var = NULL;

    when_null_status(options_var, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease_options, exit, status = amxd_status_parameter_not_found);

    ht_params = amxc_var_constcast(amxc_htable_t, options_var);
    amxc_htable_for_each(hit, ht_params) {

        key_name = amxc_htable_it_get_key(hit);
        key_var = GET_UINT32(amxc_var_get_key(options_var, key_name, AMXC_VAR_FLAG_DEFAULT), IP_DHCP_LEASE_OPTION_TAG);
        raw_var = GET_CHAR(amxc_var_get_key(options_var, key_name, AMXC_VAR_FLAG_DEFAULT), IP_DHCP_LEASE_OPTION_RAW);
        if((raw_var == NULL) || (raw_var[0] == '\0')) {
            SAH_TRACEZ_WARNING(ME_DHCP, "Option with no value parameter found -> continue");
            continue;
        }

        if(get_info_single_option(key_var, raw_var, lease_info, lease_options) != amxd_status_ok) {
            SAH_TRACEZ_WARNING(ME_DHCP, "Failed to add option with tag %i -> continue", key_var);
            continue;
        }
    }
    status = amxd_status_ok;
exit:
    return status;
}

static amxd_status_t set_info_device_based_upon_options(const lease_info_t* lease_info, const amxc_var_t* lease_options) {
    const amxc_var_t* user_class_value = NULL;
    const char* user_class_value_name = NULL;
    amxd_status_t status = amxd_status_unknown_error;

    if(amxc_string_is_empty(lease_info->identifier_key)) {
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    //check if option (125) is used
    if(GET_CHAR(lease_options, IP_DHCP_PARAMETER_VENDOR_SPECIFIC_INFORMATION_SERIAL) != NULL) {
        if(!gmap_device_setTag(amxc_string_get(lease_info->identifier_key, 0), GMAP_TAG_MANAGEABLE, NULL, gmap_traverse_this)) {
            status = amxd_status_invalid_arg;
            SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set/add gmap_device tag: %s", GMAP_TAG_MANAGEABLE);
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Set gmap_device tag: %s", GMAP_TAG_MANAGEABLE);
        }
    }
    //check if option (77) is used
    user_class_value = GET_ARG(lease_options, IP_DHCP_PARAMETER_USER_CLASS_ID);
    if(amxc_var_is_null(user_class_value) == false) {
        user_class_value_name = amxc_var_constcast(cstring_t, amxc_var_get_first(user_class_value));
        if(user_class_value_name != NULL) {
            if(!gmap_device_setName(amxc_string_get(lease_info->identifier_key, 0), user_class_value_name, GMAP_DISCOVERY_SOURCE_USER_CLASS_ID)) {
                SAH_TRACEZ_ERROR(ME_DHCP, "Failed to add gmap_device name '%s'", GMAP_DISCOVERY_SOURCE_USER_CLASS_ID);
                status = amxd_status_invalid_arg;
                goto exit;
            } else {
                SAH_TRACEZ_INFO(ME_DHCP, "Add gmap_device name '%s'", GMAP_DISCOVERY_SOURCE_USER_CLASS_ID);
            }
        }
    }

    status = amxd_status_ok;
exit:
    return status;
}

static amxd_status_t set_info_device(const lease_info_t* lease_info, amxc_var_t* lease_options) {
    amxd_status_t status = amxd_status_unknown_error;

    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease_options, exit, status = amxd_status_parameter_not_found);
    when_str_empty_status(lease_info->identifier, exit, status = amxd_status_parameter_not_found);
    if(amxc_string_is_empty(lease_info->identifier_key)) {
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    if(gmap_device_setTag(amxc_string_get(lease_info->identifier_key, 0), "ipv4 ipv6 dhcp", NULL, gmap_traverse_this) == 0) {//set tag -> enable mib_ip
        status = amxd_status_invalid_arg;
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set/add gmap_device tag: ipv4 ipv6 dhcp");
        goto exit;
    } else {
        SAH_TRACEZ_INFO(ME_DHCP, "Set gmap_device tag: ipv4 ipv6 dhcp");
    }

    //do things based upon options that are in the lease object
    set_info_device_based_upon_options(lease_info, lease_options);

    amxc_var_add_key(cstring_t, lease_options, IP_DHCP_PARAMETER_OPTION_PHYSADDRESS, lease_info->identifier);

    //set information in the device
    if(!gmap_device_set(amxc_string_get(lease_info->identifier_key, 0), lease_options)) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set/add gmap_device options");
        status = amxd_status_invalid_arg;
        goto exit;
    } else {
        SAH_TRACEZ_INFO(ME_DHCP, "Set gmap_device options.");
    }

    //set device active/inactive
    if(!gmap_device_setActive(amxc_string_get(lease_info->identifier_key, 0), lease_info->active)) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set param 'active'");
        status = amxd_status_invalid_arg;
        goto exit;
    } else {
        SAH_TRACEZ_INFO(ME_DHCP, "Set gmap_device 'active'");
    }

    //add device name: friendly_name
    if(!amxc_string_is_empty(lease_info->friendly_name)) {
        if(!gmap_device_setName(amxc_string_get(lease_info->identifier_key, 0), amxc_string_get(lease_info->friendly_name, 0), GMAP_DISCOVERY_SOURCE_NAME_DHCP)) {
            SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set name '%s'", GMAP_DISCOVERY_SOURCE_NAME_DHCP);
            status = amxd_status_invalid_arg;
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Set gmap_device name '%s'", GMAP_DISCOVERY_SOURCE_NAME_DHCP);
        }
    }

    status = amxd_status_ok;
exit:
    return status;
}

static amxd_status_t add_ip_addr_object(const lease_info_t* lease_info) {
    amxd_status_t status = amxd_status_unknown_error;
    gmap_ip_address_scope_t scope;
    const cstring_t scope_string = NULL;
    const cstring_t status_value = NULL;
    amxc_var_t ip;

    amxc_var_init(&ip);

    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_str_empty_status(lease_info->ip_value, exit, status = amxd_status_parameter_not_found);
    if(amxc_string_is_empty(lease_info->identifier_key)) {
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    status = gmap_ip_addressScope(lease_info->family, lease_info->ip_value, &scope);
    when_failed(status, exit);
    scope_string = gmap_ip_address_scope2string(scope);

    if((!lease_info->reserved_value_changed) || (!lease_info->active)) {
        //The first condition avoid the problem of removing a static lease of a disconnected devices, without this condition
        //it will be activated again on changes of the reserved flag. The second condition says if the lease is not active, it
        //better not activate it (Ex: a new device created by vpn but never connected yet...)
        status_value = (lease_info->active ? GMAP_IP_STATUS_REACHABLE : GMAP_IP_STATUS_NOT_REACHABLE);
    }

    status = gmap_ip_device_get_address(amxc_string_get(lease_info->identifier_key, 0), lease_info->family, lease_info->ip_value, &ip);
    if(status != amxd_status_ok) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Could not get the object with id %s", amxc_string_get(lease_info->identifier_key, 0));
        goto exit;
    }

    if(amxc_var_is_null(&ip)) {
        status = gmap_ip_device_add_address(amxc_string_get(lease_info->identifier_key, 0), lease_info->family, lease_info->ip_value, scope_string, status_value, GMAP_DISCOVERY_SOURCE_IPADDRESS_DHCP, lease_info->reserved);
        if(status != amxd_status_ok) {
            SAH_TRACEZ_ERROR(ME_DHCP, "Failed to add IPAddress. object -> check if mib_ip is active");
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Add IPAddress. object");
        }
    } else {
        status = gmap_ip_device_set_address(amxc_string_get(lease_info->identifier_key, 0), lease_info->family, lease_info->ip_value, scope_string, status_value, GMAP_DISCOVERY_SOURCE_IPADDRESS_DHCP, lease_info->reserved);
        if(status != amxd_status_ok) {
            SAH_TRACEZ_ERROR(ME_DHCP, "Failed to set already existing IPAddress. object -> check if mib_ip is active");
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Update/Set IPAddress. object");
        }
    }
exit:
    amxc_var_clean(&ip);
    return status;
}

static amxd_status_t get_previous_device_info(lease_info_t* lease_info, amxc_var_t* device) {
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* device_param = NULL;
    amxc_var_t* retval_obj = NULL;
    bool previous_reserved_value = lease_info->reserved;

    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    if(amxc_string_is_empty(lease_info->mac_value_key) || amxc_string_is_empty(lease_info->identifier_key)) {
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    retval_obj = gmap_device_get(amxc_string_get(lease_info->identifier_key, 0), GMAP_NO_ACTIONS);
    device_param = GETI_ARG(retval_obj, 0);
    if(device_param == NULL) {
        if(lease_info->is_wifi_bridge) {
            // the device is behind a wifi brige, get the device here
            retval_obj = gmap_device_get(amxc_string_get(lease_info->mac_value_key, 0), GMAP_NO_ACTIONS);
            device_param = GETI_ARG(retval_obj, 0);
        }
        // else the device is not yet detected on link layer
    }

    if(device_param != NULL) {
        status = get_reserved_info_from_device(device_param, &previous_reserved_value);
        amxc_var_copy(device, device_param);
        SAH_TRACEZ_INFO(ME_DHCP, "Found a device with a correlating identifier/mac address");
        when_failed(status, exit);
    }
    lease_info->reserved_value_changed = (previous_reserved_value != lease_info->reserved);
    status = amxd_status_ok;

exit:
    amxc_var_delete(&retval_obj);
    return status;
}

static amxd_status_t setup_gmap_device(const lease_info_t* lease_info, const amxc_var_t* old_device) {
    amxd_status_t status = amxd_status_unknown_error;
    const cstring_t param = NULL;
    amxc_var_t values;

    amxc_var_init(&values);
    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    if(amxc_string_is_empty(lease_info->mac_value_key) || amxc_string_is_empty(lease_info->identifier_key)) {
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    //check if old_device is null, if not null check if this is an ipaddr in another device -> if so get some value and delete the address
    if((GET_CHAR(old_device, IP_DHCP_PARAMETER_ID_VALUE) == NULL) || (strcmp(GET_CHAR(old_device, IP_DHCP_PARAMETER_ID_VALUE), amxc_string_get(lease_info->identifier_key, 0)) != 0)) {
        if(GET_CHAR(old_device, IP_DHCP_PARAMETER_ID_VALUE) != NULL) {//device was found with mac address -> stands behind a bridge
            param = GET_CHAR(old_device, IP_DHCP_PARAMETER_OPTION_LAYER2INTERFACE);
            if(param == NULL) {
                SAH_TRACEZ_WARNING(ME_DHCP, "Could not find '%s' in gmap device, behind bridge with mac %s", IP_DHCP_PARAMETER_OPTION_LAYER2INTERFACE, lease_info->mac_value);
            } else {
                amxc_var_add_key(cstring_t, &values, IP_DHCP_PARAMETER_OPTION_LAYER2INTERFACE, param);
            }

            param = GET_CHAR(old_device, IP_DHCP_PARAMETER_OPTION_INTERFACE_NAME);
            if(param == NULL) {
                SAH_TRACEZ_WARNING(ME_DHCP, "Could not find '%s' in gmap device, behind bridge with mac %s", IP_DHCP_PARAMETER_OPTION_INTERFACE_NAME, lease_info->mac_value);
            } else {
                amxc_var_add_key(cstring_t, &values, IP_DHCP_PARAMETER_OPTION_INTERFACE_NAME, param);
            }

            //remove the ipaddress from the device behind the bridge
            status = gmap_ip_device_delete_address(amxc_string_get(lease_info->mac_value_key, 0), lease_info->family, lease_info->ip_value);
            if(status != amxd_status_ok) {
                SAH_TRACEZ_WARNING(ME_DHCP, "Could not remove ip address: %s of device: %s", lease_info->ip_value, amxc_string_get(lease_info->mac_value_key, 0));
                status = amxd_status_ok; //but dont fail
            }
        }

        if(!gmap_devices_createDevice_ext(amxc_string_get(lease_info->identifier_key, 0), GMAP_DISCOVERY_SOURCE_CREATION_DHCP, "lan edev mac physical eth ipv4 ipv6 dhcp", true, NULL, &values)) {
            SAH_TRACEZ_ERROR(ME_DHCP, "Failed to create a gmap device");
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Created gmap device with id: %s", amxc_string_get(lease_info->identifier_key, 0));
        }
    }
    status = amxd_status_ok;
exit:
    amxc_var_clean(&values);
    return status;
}

static amxd_status_t get_reserved_info_from_device(const amxc_var_t* device_param, bool* reserved) {
    amxd_status_t status = amxd_status_unknown_error;
    uint32_t family_old_device = 0;
    const char* id_old_device = NULL;
    const char* ip_address_old_device = NULL;
    amxc_var_t ip;
    amxc_var_init(&ip);

    when_null_status(device_param, exit, status = amxd_status_invalid_function_argument);

    id_old_device = GET_CHAR(device_param, IP_DHCP_PARAMETER_ID_VALUE);
    when_str_empty_status(id_old_device, exit, status = amxd_status_parameter_not_found);

    //get ipaddress value
    ip_address_old_device = GET_CHAR(device_param, IP_DHCP_PARAMETER_IP_ADDRESS_VALUE);
    if((ip_address_old_device == NULL) || (ip_address_old_device[0] == '\0')) {
        status = amxd_status_ok;
        goto exit;
    }

    //get ipaddress object
    family_old_device = gmap_ip_family(ip_address_old_device);
    status = gmap_ip_device_get_address(id_old_device, family_old_device, ip_address_old_device, &ip);
    when_failed(status, exit);
    if(amxc_var_is_null(&ip)) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Could not get the object with id %s", id_old_device);
        status = amxd_status_object_not_found;
        goto exit;
    }

    // Recover the last value of IPv4Address.Reserved
    *reserved = GET_BOOL(&ip, IP_DHCP_PARAMETER_OPTION_RESERVED);
exit:
    amxc_var_clean(&ip);
    return status;
}

static amxd_status_t get_default_info_lease(const amxc_var_t* lease, lease_info_t* lease_info) {
    amxd_status_t status = amxd_status_invalid_function_argument;
    const cstring_t mac_value = GET_CHAR(lease, IP_DHCP_LEASE_OPTION_MAC);
    const cstring_t ip_value = GET_CHAR(lease, IP_DHCP_LEASE_OPTION_IP);
    const cstring_t friendly_name = GET_CHAR(lease, IP_DHCP_LEASE_OPTION_NAME);
    const bool reserved = GET_BOOL(lease, IP_DHCP_PARAMETER_OPTION_RESERVED);
    char* valid_mac_key = NULL;

    when_null(lease_info, exit);
    when_null(lease, exit);

    if((mac_value == NULL) || (ip_value == NULL)) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Invalid field in the lease msg");
        status = amxd_status_parameter_not_found;
        goto exit;
    }

    if(friendly_name != NULL) {
        amxc_string_append(lease_info->friendly_name, friendly_name, strlen(friendly_name));
    }
    lease_info->reserved = reserved;
    strncpy(lease_info->mac_value, mac_value, MAC_MAX_LENGTH - 1);
    lease_info->mac_value[MAC_MAX_LENGTH - 1] = '\0';
    str_to_upper(lease_info->mac_value);
    strncpy(lease_info->ip_value, ip_value, IP_MAX_LENGTH - 1);
    lease_info->ip_value[IP_MAX_LENGTH - 1] = '\0';

    valid_mac_key = gmap_create_valid_object_name(lease_info->mac_value);
    if(!valid_mac_key) {
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to get a valid key");
        goto exit;
    }
    amxc_string_append(lease_info->mac_value_key, valid_mac_key, strlen(valid_mac_key));
    lease_info->family = gmap_ip_family(lease_info->ip_value);

    status = amxd_status_ok;
exit:
    free(valid_mac_key);
    return status;
}

static amxd_status_t get_basic_info_from_lease(const amxc_var_t* lease, lease_info_t* lease_info) {

    amxd_status_t status = amxd_status_unknown_error;
    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease, exit, status = amxd_status_parameter_not_found);

    //fill lease_info object
    status = get_default_info_lease(lease, lease_info);
    when_failed(status, exit);

    //check valid ip
    if((strncmp(lease_info->ip_value, "0.0.0.0", strlen(lease_info->ip_value)) == 0)) {
        SAH_TRACEZ_ERROR(ME_DHCP, "invalid value for ip ( == 0.0.0.0 )");
        status = amxd_status_invalid_value;
        goto exit;
    }

    //check is_wifi_bridge && set lease_info->identifier
    status = ip_wifi_br_check_dhcp_lease(lease_info);

exit:
    return status;
}

static amxd_status_t handle_dhcp_lease_msg_new(const amxc_var_t* lease_new, lease_info_t* lease_info) {
    amxc_var_t* lease_options = NULL;
    amxd_status_t status = amxd_status_unknown_error;
    amxc_var_t* old_device = NULL;

    amxc_var_new(&old_device);
    amxc_var_new(&lease_options);
    amxc_var_set_type(lease_options, AMXC_VAR_ID_HTABLE);

    when_null_status(lease_info, exit, status = amxd_status_parameter_not_found);
    when_null_status(lease_new, exit, status = amxd_status_parameter_not_found);

    //get information from the options_request part of the lease
    status = get_options_from_lease(lease_new, lease_info, lease_options);
    when_failed(status, exit);

    //get needed information from lease
    status = get_basic_info_from_lease(lease_new, lease_info);
    when_failed(status, exit);

    //get the old device if it exists (device with the same identifier, or mac address)
    status = get_previous_device_info(lease_info, old_device);
    when_failed(status, exit);

    //create the device if it does not exists yet, take some info over from the old device (device with the same identifier, or mac address)
    status = setup_gmap_device(lease_info, old_device);
    when_failed(status, exit);

    //set information in the device object
    status = set_info_device(lease_info, lease_options);
    when_failed(status, exit);

    //create/set the ipaddress object of the device
    status = add_ip_addr_object(lease_info);

exit:
    amxc_var_delete(&old_device);
    amxc_var_delete(&lease_options);
    return status;
}

amxd_status_t gmap_dhcp_handle_lease_msg(const amxc_var_t* const lease, bool active) {

    amxd_status_t status = amxd_status_ok;
    lease_info_t lease_info;
    const cstring_t notification_event = NULL;
    amxc_string_new(&(lease_info.client_id_value), 0);
    amxc_string_new(&(lease_info.friendly_name), 0);
    amxc_string_new(&(lease_info.identifier_key), 0);
    amxc_string_new(&(lease_info.mac_value_key), 0);
    lease_info.active = active;

    when_null_status(lease, exit, status = amxd_status_parameter_not_found);
    notification_event = GET_CHAR(lease, IP_DHCP_LEASE_NOTIFICATION);
    when_str_empty_status(notification_event, exit, status = amxd_status_parameter_not_found);

    if(strncmp(notification_event, IP_DHCP_LEASE_NEW, strlen(notification_event)) == 0) {
        status = handle_dhcp_lease_msg_new(lease, &lease_info);
        when_failed(status, exit);
    } else if(strncmp(notification_event, IP_DHCP_LEASE_REMOVE, strlen(notification_event)) == 0) {
        status = get_basic_info_from_lease(lease, &lease_info); //get needed information from lease
        when_failed(status, exit);

        gmap_device_clearTag(amxc_string_get(lease_info.identifier_key, 0), GMAP_TAG_MANAGEABLE, NULL, gmap_traverse_this);   // clear the tag from the real device

        status = gmap_ip_device_delete_address(amxc_string_get(lease_info.identifier_key, 0), lease_info.family, lease_info.ip_value);
        if(status != amxd_status_ok) {
            SAH_TRACEZ_WARNING(ME_DHCP, "Could not remove ip address: %s of device: %s (could already be removed)", lease_info.ip_value, amxc_string_get(lease_info.mac_value_key, 0));
            goto exit;
        } else {
            SAH_TRACEZ_INFO(ME_DHCP, "Removed ipaddress from device with id: %s", amxc_string_get(lease_info.identifier_key, 0));
        }
    }
exit:

    if(status == amxd_status_ok) {
        SAH_TRACEZ_INFO(ME_DHCP, "Dhcp lease with notification '%s' was handled correctly", notification_event);
    } else {
        SAH_TRACEZ_ERROR(ME_DHCP, "Failed to handle dhcp lease with notification %s, exit error: %i", notification_event, (int) status);
    }

    amxc_string_delete(&(lease_info.identifier_key));
    amxc_string_delete(&(lease_info.mac_value_key));
    amxc_string_delete(&(lease_info.client_id_value));
    amxc_string_delete(&(lease_info.friendly_name));
    return status;
}

