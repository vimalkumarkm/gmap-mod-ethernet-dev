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
#include <amxc/amxc.h>

#include <amxp/amxp.h>
#include <amxp/amxp_signal.h>
#include <amxd/amxd_types.h>
#include <string.h>

#include <amxb/amxb_types.h>
#include <libmnl/libmnl.h>
#include <linux/netlink.h>
#include <unistd.h>

#include "mock.h"


amxc_var_t* __wrap_gmap_device_get(const char* key,
                                   UNUSED uint32_t flags) {
    amxc_var_t* fields = (amxc_var_t*) mock();
    check_expected(key);
    if(fields == NULL) {
        return NULL;
    } else {
        amxc_var_t* retval = NULL;
        const amxc_htable_t* fields_htable = amxc_var_constcast(amxc_htable_t, fields);
        assert_non_null(fields_htable);
        amxc_var_new(&retval);
        amxc_var_set_type(retval, AMXC_VAR_ID_LIST);
        amxc_var_add(amxc_htable_t, retval, fields_htable);
        return retval;
    }
}

bool __wrap_gmap_device_set(const char* key,
                            amxc_var_t* values) {

    check_expected(key);
    check_expected(values);
    return true;
}

bool __wrap_gmap_devices_createDevice(UNUSED const char* key,
                                      UNUSED const char* discovery_source,
                                      UNUSED const char* tags, UNUSED bool persistent,
                                      UNUSED const char* default_name) {
    fail_msg("should not use mac as key anymore, should use createDeviceOrGetKey instead");
    return false;
}

bool __wrap_gmap_devices_createDevice_ext(UNUSED const char* key,
                                          UNUSED const char* discovery_source,
                                          UNUSED const char* tags, UNUSED bool persistent,
                                          UNUSED const char* default_name, UNUSED amxc_var_t* values) {
    fail_msg("should not use mac as key anymore, should use createDeviceOrGetKey instead");
    return false;
}

bool __wrap_gmap_devices_createDeviceOrGetKey(char** target_key,
                                              bool* target_exists,
                                              const char* mac,
                                              UNUSED const char* discovery_source,
                                              const char* tags, UNUSED bool persistent,
                                              UNUSED const char* default_name, amxc_var_t* values) {


    const mock_gmap_devices_createDeviceOrGetKey_mockdata_t* mockdata =
        (const mock_gmap_devices_createDeviceOrGetKey_mockdata_t*) mock();
    assert_non_null(mockdata);
    assert_non_null(target_key);
    check_expected(mac);
    check_expected(tags);
    if(target_exists) {
        *target_exists = mockdata->will_return_already_exists;
    }
    *target_key = strdup((const char*) mockdata->will_return_key);
    if(mockdata->expected_value_string1 != NULL) {
        const char* actual_value = GET_CHAR(values, mockdata->expected_key1);
        assert_non_null(actual_value);
        assert_string_equal(mockdata->expected_value_string1, actual_value);
    }

    return mockdata->will_return_success;
}

bool __wrap_gmap_devices_find(const char* expression, uint32_t flags, amxc_var_t* ret) {
    check_expected(expression);
    check_expected(flags);
    amxc_var_t* devices_var_list = (amxc_var_t*) mock();
    if(devices_var_list == NULL) {
        return false;
    } else {
        const amxc_llist_t* devices_list = amxc_var_constcast(amxc_llist_t, devices_var_list);
        assert_non_null(devices_list);
        amxc_var_set_type(ret, AMXC_VAR_ID_LIST);
        amxc_var_add(amxc_llist_t, ret, devices_list);
        return true;
    }
}

char* __wrap_gmap_devices_findByMac(const char* mac) {
    check_expected(mac);
    return (char*) mock();
}

bool __wrap_gmap_device_setTag(const char* key, UNUSED const char* tags, UNUSED const char* expression, UNUSED gmap_traverse_mode_t mode) {
    check_expected(key);
    check_expected(tags);
    check_expected(expression);
    check_expected(mode);
    return true;
}

size_t __wrap_mnl_nlmsg_get_payload_len(UNUSED const struct nlmsghdr* nlh) {
    size_t len = 0;
    return len;
}

void* __wrap_mnl_nlmsg_get_payload(UNUSED const struct nlmsghdr* nlh) {
    return NULL;
}

int __wrap_mnl_attr_parse(UNUSED const struct nlmsghdr* nlh,
                          UNUSED unsigned int offset,
                          UNUSED mnl_attr_cb_t cb,
                          UNUSED void* data) {
    return 0;
}

void* __wrap_mnl_attr_get_payload(UNUSED const struct nlattr* attr) {
    return NULL;
}

struct mnl_socket* __wrap_mnl_socket_open(UNUSED int bus) {
    return NULL;
}

int __wrap_mnl_socket_bind(UNUSED struct mnl_socket* nl,
                           UNUSED unsigned int groups,
                           UNUSED pid_t pid) {
    return 0;
}

int __wrap_mnl_socket_close(UNUSED struct mnl_socket* nl) {
    return 0;
}

int __wrap_mnl_socket_get_fd(UNUSED const struct mnl_socket* nl) {
    return 0;
}

int __wrap_mnl_attr_type_valid(UNUSED const struct nlattr* attr,
                               UNUSED uint16_t maxtype) {
    return 0;
}

ssize_t __wrap_mnl_socket_recvfrom(UNUSED const struct mnl_socket* nl,
                                   UNUSED void* buf,
                                   UNUSED size_t siz) {
    ssize_t size = 0;
    return size;
}

ssize_t __wrap_mnl_socket_sendto(UNUSED const struct mnl_socket* nl,
                                 UNUSED const void* req,
                                 UNUSED size_t siz) {
    ssize_t size = 0;
    return size;
}

int __wrap_mnl_cb_run(UNUSED const void* buf,
                      UNUSED size_t numbytes,
                      UNUSED unsigned int seq,
                      UNUSED unsigned int portid,
                      UNUSED mnl_cb_t cb_data,
                      UNUSED void* data) {
    return 0;
}

bool __wrap_gmap_devices_setLink(const char* upper,
                                 const char* lower,
                                 const char* type) {
    check_expected(upper);
    check_expected(lower);
    check_expected(type);
    return false;
}

bool __wrap_gmap_devices_unlink(const char* upper,
                                const char* lower) {
    check_expected(upper);
    check_expected(lower);
    return false;
}

gmap_query_t* __wrap_gmap_query_open_ext(const char* expression, UNUSED const char* name, gmap_query_cb_t fn, void* user_data) {
    gmap_query_t* retval = (gmap_query_t*) mock();
    check_expected(expression);
    if(retval != NULL) {
        retval->fn = fn;
        retval->data = user_data;
    }
    return retval;
}

void __wrap_gmap_query_close(gmap_query_t* query) {
    check_expected(query);
}

amxd_status_t __wrap_gmap_ip_device_delete_address(const char* key, UNUSED uint32_t family, const char* address) {
    check_expected(key);
    check_expected(address);
    return mock();
}

amxb_bus_ctx_t* __wrap_amxb_be_who_has(UNUSED const char* object_path) {
    amxb_bus_ctx_t* rv = NULL;
    rv = (amxb_bus_ctx_t*) mock();
    return rv;
}
