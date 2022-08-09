/****************************************************************************
**
** Copyright (c) 2021 SoftAtHome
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
#if !defined(__GMAP_ETH_DEV_MOCK_H__)
#define __GMAP_ETH_DEV_MOCK_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxd/amxd_types.h>
#include <amxb/amxb_types.h>
#include <amxb/amxb_be.h>
#include <amxo/amxo.h>

#include <libmnl/libmnl.h>
#include <gmap/gmap.h>
#include <linux/netlink.h>
#include <stdint.h>
#include <unistd.h>

#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>

#define UNUSED __attribute__((unused))

// dummy backend functions
int test_register_dummy_be(void);
int test_unregister_dummy_be(void);
void connection_read(UNUSED int fd, UNUSED void* priv);

int _dummy_main(int reason, amxd_dm_t* dm, amxo_parser_t* parser);
amxd_status_t dummy_function(UNUSED amxd_object_t* object,
                             amxd_function_t* func, UNUSED amxc_var_t* args,
                             amxc_var_t* ret);
void dummy_set_file(const char* function, const char* file);

/**
 * Transparent type.
 */
typedef struct {
    const char* will_return_key;
    bool will_return_already_exists;
    /** returnvalue of @ref gmap_devices_createDeviceOrGetKey() */
    bool will_return_success;
    const char* expected_key1;
    const char* expected_value_string1;
} mock_gmap_devices_createDeviceOrGetKey_mockdata_t;

/**
 *
 * `mock()` value is copied and must be of type @ref amxc_var_t of type @ref AMXC_VAR_ID_HTABLE.
 * Actual return value of @ref gmap_device_get will be of type @ref AMXC_VAR_ID_LIST.
 */
amxc_var_t* __wrap_gmap_device_get(const char* key, uint32_t flags);

bool __wrap_gmap_device_set(const char* key,
                            amxc_var_t* values);

bool __wrap_gmap_devices_createDevice(const char* key,
                                      const char* discovery_source,
                                      const char* tags, bool persistent,
                                      const char* default_name);
bool __wrap_gmap_devices_createDevice_ext(const char* key,
                                          const char* discovery_source,
                                          const char* tags, bool persistent,
                                          const char* default_name, amxc_var_t* values);

/**
 *
 * `mock()` value is of type @ref mock_gmap_devices_createDeviceOrGetKey_mockdata_t.
 */
bool __wrap_gmap_devices_createDeviceOrGetKey(char** target_key,
                                              bool* target_exists,
                                              const char* mac,
                                              const char* discovery_source,
                                              const char* tags, bool persistent,
                                              const char* default_name, amxc_var_t* values);

/**
 *
 * `mock()` value is copied and must be of type @ref amxc_var_t of type @ref AMXC_VAR_ID_LIST with
 *   items of type @ref AMXC_VAR_ID_CSTRING.
 *
 * Contrary to the above but consistent with actual implementation,
 * value put in `ret` will be of type @ref AMXC_VAR_ID_LIST with items of type @ref AMXC_VAR_ID_LIST
 *   (list in list) with items of type @ref AMXC_VAR_ID_CSTRING.
 */
bool __wrap_gmap_devices_find(const char* expression, uint32_t flags, amxc_var_t* ret);

char* __wrap_gmap_devices_findByMac(const char* mac);

bool __wrap_gmap_device_setTag(const char* key, const char* tags, const char* expression, gmap_traverse_mode_t mode);

size_t __wrap_mnl_nlmsg_get_payload_len(UNUSED const struct nlmsghdr* nlh);
void* __wrap_mnl_nlmsg_get_payload(UNUSED const struct nlmsghdr* nlh);
int __wrap_mnl_attr_parse(UNUSED const struct nlmsghdr* nlh,
                          UNUSED unsigned int offset, UNUSED mnl_attr_cb_t cb,
                          UNUSED void* data);
void* __wrap_mnl_attr_get_payload(UNUSED const struct nlattr* attr);
struct mnl_socket* __wrap_mnl_socket_open(UNUSED int bus);
int __wrap_mnl_socket_bind(UNUSED struct mnl_socket* nl,
                           UNUSED unsigned int groups, UNUSED pid_t pid);
int __wrap_mnl_socket_close(UNUSED struct mnl_socket* nl);
int __wrap_mnl_socket_get_fd(UNUSED const struct mnl_socket* nl);
int __wrap_mnl_attr_type_valid(UNUSED const struct nlattr* attr,
                               UNUSED uint16_t maxtype);
ssize_t __wrap_mnl_socket_recvfrom(UNUSED const struct mnl_socket* nl,
                                   UNUSED void* buf, UNUSED size_t siz);
ssize_t __wrap_mnl_socket_sendto(UNUSED const struct mnl_socket* nl,
                                 UNUSED const void* req, UNUSED size_t siz);
int __wrap_mnl_cb_run(UNUSED const void* buf, UNUSED size_t numbytes,
                      UNUSED unsigned int seq, UNUSED unsigned int portid,
                      UNUSED mnl_cb_t cb_data, UNUSED void* data);
bool __wrap_gmap_devices_setLink(UNUSED const char* upper,
                                 UNUSED const char* lower,
                                 UNUSED const char* type);
bool __wrap_gmap_devices_unlink(const char* upper,
                                const char* lower);
gmap_query_t* __wrap_gmap_query_open_ext(const char* expression, const char* name,
                                         gmap_query_cb_t fn, void* user_data);
void __wrap_gmap_query_close(gmap_query_t* query);
amxd_status_t __wrap_gmap_ip_device_delete_address(const char* key, uint32_t family, const char* address);
amxb_bus_ctx_t* __wrap_amxb_be_who_has(UNUSED const char* object_path);

#ifdef __cplusplus
}
#endif

#endif // __GMAP_ETH_DEV_MOCK_H__
