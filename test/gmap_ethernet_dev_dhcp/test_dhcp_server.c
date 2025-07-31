/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2022 SoftAtHome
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

#include "test_dhcp_server.h"
#include "test_dhcp_context.h"

#include <stdarg.h> // needed for cmocka
#include <setjmp.h> // needed for cmocka
#include <unistd.h> // needed for cmocka
#include <cmocka.h>

#include "gmap_eth_dev_dhcp_server.h"
#include <string.h>
#include <sys/socket.h>
#include <stdio.h>
#include <amxc/amxc.h> // needed for <amxp/amxp.h>
#include <amxp/amxp.h> // needed for <amxd/amxd_object.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>
#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>
#include <amxut/amxut_macros.h>
#include <malloc.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "../common/mock_gmap.h"
#include "../common/mock_discoping.h"
#include "../common/mock_netmodel.h"


static void s_char_to_string(amxc_string_t* out,
                             const char* chararray) {
    if(chararray == NULL) {
        amxc_string_append(out, "NULL", 4);
    } else {
        amxc_string_append(out, "\"", 1);
        amxc_string_append(out, chararray, strlen(chararray));
        amxc_string_append(out, "\"", 1);
    }
}

static void s_client_to_string(amxc_string_t* out,
                               const gmap_dhcp_client_t* client) {
    if(client == NULL) {
        amxc_string_append(out, "NULL", 4);
    } else {
        amxc_string_appendf(out, "(gmap_dhcp_client_t){.index = %" PRIu32, client->index);
        amxc_string_appendf(out, ", .path = ");
        s_char_to_string(out, client->path);
        amxc_string_appendf(out, ", .tr181_path = ");
        s_char_to_string(out, client->tr181_path);
        amxc_string_appendf(out, ", .chaddr = ");
        s_char_to_string(out, client->chaddr);
        amxc_string_appendf(out, ", .active = %s}", client->active ? "true" : "false");
    }
}

static void s_static_address_to_string(amxc_string_t* out,
                                       const gmap_dhcp_static_address_t* addr) {
    if(addr == NULL) {
        amxc_string_append(out, "NULL", 4);
    } else {
        amxc_string_appendf(out, "(gmap_dhcp_static_address_t){.index = %" PRIu32, addr->index);
        amxc_string_appendf(out, ", .ip_address = ");
        s_char_to_string(out, addr->ip_address);
        amxc_string_appendf(out, ", .mac_address = ");
        s_char_to_string(out, addr->mac_address);
        amxc_string_appendf(out, ", .enable = %s}", addr->enable ? "true" : "false");
    }
}

static void s_client_address_to_string(amxc_string_t* out,
                                       const gmap_dhcp_address_t* addr) {
    if(addr == NULL) {
        amxc_string_append(out, "NULL", 4);
    } else {
        amxc_string_appendf(out, "(gmap_dhcp_address_t){.index = %" PRIu32, addr->index);
        amxc_string_appendf(out, ", .ip_address = ");
        s_char_to_string(out, addr->ip_address);
        amxc_string_appendf(out, ", .is_static = %s}", addr->is_static ? "true" : "false");
    }
}

static void s_client_option_to_string(amxc_string_t* out,
                                      const gmap_dhcp_option_t* option) {
    if(option == NULL) {
        amxc_string_append(out, "NULL", 4);
    } else {
        amxc_string_appendf(out, "(gmap_dhcp_option_t){.index = %" PRIu32, option->index);
        amxc_string_appendf(out, ", .tag = %" PRIu32, option->tag);
        amxc_string_appendf(out, ", .value = ");
        s_char_to_string(out, option->value);
        amxc_string_appendf(out, "}");
    }
}

static inline bool s_str_equal(const char* lhs,
                               const char* rhs) {
    return (lhs == rhs) || (lhs != NULL && rhs != NULL && strcmp(lhs, rhs) == 0);
}

static void s_assert_dhcp_client(const gmap_dhcp_client_t* actual,
                                 const gmap_dhcp_client_t* expected,
                                 const char* file,
                                 int line) {
    bool success;

    if((actual == NULL) && (expected != NULL)) {
        success = false;
    } else if((actual != NULL) && (expected == NULL)) {
        success = false;
    } else if(actual == expected) {
        success = true;
    } else {
        success = ((actual->index == expected->index) &&
                   s_str_equal(actual->path, expected->path) &&
                   s_str_equal(actual->tr181_path, expected->tr181_path) &&
                   s_str_equal(actual->chaddr, expected->chaddr) &&
                   (actual->active == expected->active));
    }

    if(!success) {
        amxc_string_t actual_str;
        amxc_string_t expected_str;

        amxc_string_init(&actual_str, 0);
        amxc_string_init(&expected_str, 0);

        s_client_to_string(&actual_str, actual);
        s_client_to_string(&expected_str, expected);

        print_message("Received incorrect client:\n");
        print_message("*   actual: %s\n", amxc_string_get(&actual_str, 0));
        print_message("* expected: %s\n", amxc_string_get(&expected_str, 0));

        amxc_string_clean(&actual_str);
        amxc_string_clean(&expected_str);

        _fail(file, line);
    }
}

static void s_assert_dhcp_static_address(const gmap_dhcp_static_address_t* actual,
                                         const gmap_dhcp_static_address_t* expected,
                                         const char* file,
                                         int line) {
    bool success;

    if((actual == NULL) && (expected != NULL)) {
        success = false;
    } else if((actual != NULL) && (expected == NULL)) {
        success = false;
    } else if(actual == expected) {
        success = true;
    } else {
        success = ((actual->index == expected->index) &&
                   s_str_equal(actual->ip_address, expected->ip_address) &&
                   s_str_equal(actual->mac_address, expected->mac_address) &&
                   (actual->enable == expected->enable));
    }

    if(!success) {
        amxc_string_t actual_str;
        amxc_string_t expected_str;

        amxc_string_init(&actual_str, 0);
        amxc_string_init(&expected_str, 0);

        s_static_address_to_string(&actual_str, actual);
        s_static_address_to_string(&expected_str, expected);

        print_message("Received incorrect static address:\n");
        print_message("*   actual: %s\n", amxc_string_get(&actual_str, 0));
        print_message("* expected: %s\n", amxc_string_get(&expected_str, 0));

        amxc_string_clean(&actual_str);
        amxc_string_clean(&expected_str);

        _fail(file, line);
    }
}

static void s_assert_dhcp_address(const gmap_dhcp_address_t* actual,
                                  const gmap_dhcp_address_t* expected,
                                  const char* file,
                                  int line) {
    bool success;

    if((actual == NULL) && (expected != NULL)) {
        success = false;
    } else if((actual != NULL) && (expected == NULL)) {
        success = false;
    } else if(actual == expected) {
        success = true;
    } else {
        success = ((actual->index == expected->index) &&
                   s_str_equal(actual->ip_address, expected->ip_address) &&
                   (actual->is_static == expected->is_static));
    }

    if(!success) {
        amxc_string_t actual_str;
        amxc_string_t expected_str;

        amxc_string_init(&actual_str, 0);
        amxc_string_init(&expected_str, 0);

        s_client_address_to_string(&actual_str, actual);
        s_client_address_to_string(&expected_str, expected);

        print_message("Received incorrect client address:\n");
        print_message("*   actual: %s\n", amxc_string_get(&actual_str, 0));
        print_message("* expected: %s\n", amxc_string_get(&expected_str, 0));

        amxc_string_clean(&actual_str);
        amxc_string_clean(&expected_str);

        _fail(file, line);
    }
}

static void s_assert_dhcp_option(const gmap_dhcp_option_t* actual,
                                 const gmap_dhcp_option_t* expected,
                                 const char* file,
                                 int line) {
    bool success;

    if((actual == NULL) && (expected != NULL)) {
        success = false;
    } else if((actual != NULL) && (expected == NULL)) {
        success = false;
    } else if(actual == expected) {
        success = true;
    } else {
        success = ((actual->index == expected->index) &&
                   (actual->tag == expected->tag) &&
                   s_str_equal(actual->value, expected->value));
    }

    if(!success) {
        amxc_string_t actual_str;
        amxc_string_t expected_str;

        amxc_string_init(&actual_str, 0);
        amxc_string_init(&expected_str, 0);

        s_client_option_to_string(&actual_str, actual);
        s_client_option_to_string(&expected_str, expected);

        print_message("Received incorrect client option:\n");
        print_message("*   actual: %s\n", amxc_string_get(&actual_str, 0));
        print_message("* expected: %s\n", amxc_string_get(&expected_str, 0));

        amxc_string_clean(&actual_str);
        amxc_string_clean(&expected_str);

        _fail(file, line);
    }
}

static int s_asserted_order = -1;

static void s_init_event_order(void) {
    s_asserted_order = 0;
}

static void s_clean_event_order(void) {
    s_asserted_order = -1;
}

static void assert_event_order(const char* file,
                               int line) {
    if(s_asserted_order >= 0) {
        if(line < s_asserted_order) {
            print_error("Expected event ordering line %d after line %d, not before.\n", line, s_asserted_order);
            _fail(file, line);
        }
        s_asserted_order = line;
    }
}

static void s_on_client_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                              const gmap_dhcp_client_t* client,
                              UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_added(const gmap_dhcp_client_t* client,
                                      const char* file,
                                      int line) {
    will_return(s_on_client_added, file);
    will_return(s_on_client_added, line);
    will_return(s_on_client_added, client);
}
static void s_on_client_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                const gmap_dhcp_client_t* client,
                                UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_removed(const gmap_dhcp_client_t* client,
                                        const char* file,
                                        int line) {
    will_return(s_on_client_removed, file);
    will_return(s_on_client_removed, line);
    will_return(s_on_client_removed, client);
}
static void s_on_client_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                const gmap_dhcp_client_t* client,
                                UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_changed(const gmap_dhcp_client_t* client,
                                        const char* file,
                                        int line) {
    will_return(s_on_client_changed, file);
    will_return(s_on_client_changed, line);
    will_return(s_on_client_changed, client);
}

static void s_on_client_address_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                      const gmap_dhcp_client_t* client,
                                      const gmap_dhcp_address_t* address,
                                      UNUSED bool recent,
                                      UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_address_t* expected_address = (const gmap_dhcp_address_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_address_added(const gmap_dhcp_client_t* client,
                                              const gmap_dhcp_address_t* address,
                                              const char* file,
                                              int line) {
    will_return(s_on_client_address_added, file);
    will_return(s_on_client_address_added, line);
    will_return(s_on_client_address_added, client);
    will_return(s_on_client_address_added, address);
}
static void s_on_client_address_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_client_t* client,
                                        const gmap_dhcp_address_t* address,
                                        UNUSED bool replaced,
                                        UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_address_t* expected_address = (const gmap_dhcp_address_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_address_removed(const gmap_dhcp_client_t* client,
                                                const gmap_dhcp_address_t* address,
                                                const char* file,
                                                int line) {
    will_return(s_on_client_address_removed, file);
    will_return(s_on_client_address_removed, line);
    will_return(s_on_client_address_removed, client);
    will_return(s_on_client_address_removed, address);
}
static void s_on_client_address_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_client_t* client,
                                        const gmap_dhcp_address_t* address,
                                        UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_address_t* expected_address = (const gmap_dhcp_address_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_address_changed(const gmap_dhcp_client_t* client,
                                                const gmap_dhcp_address_t* address,
                                                const char* file,
                                                int line) {
    will_return(s_on_client_address_changed, file);
    will_return(s_on_client_address_changed, line);
    will_return(s_on_client_address_changed, client);
    will_return(s_on_client_address_changed, address);
}

static void s_on_client_option_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                     const gmap_dhcp_client_t* client,
                                     const gmap_dhcp_option_t* option,
                                     UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_option_t* expected_option = (const gmap_dhcp_option_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_option(option, expected_option, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_option_added(const gmap_dhcp_client_t* client,
                                             const gmap_dhcp_option_t* option,
                                             const char* file,
                                             int line) {
    will_return(s_on_client_option_added, file);
    will_return(s_on_client_option_added, line);
    will_return(s_on_client_option_added, client);
    will_return(s_on_client_option_added, option);
}
static void s_on_client_option_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_option_t* option,
                                       UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_option_t* expected_option = (const gmap_dhcp_option_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_option(option, expected_option, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_option_removed(const gmap_dhcp_client_t* client,
                                               const gmap_dhcp_option_t* option,
                                               const char* file,
                                               int line) {
    will_return(s_on_client_option_removed, file);
    will_return(s_on_client_option_removed, line);
    will_return(s_on_client_option_removed, client);
    will_return(s_on_client_option_removed, option);
}
static void s_on_client_option_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_option_t* option,
                                       UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_client_t* expected_client = (const gmap_dhcp_client_t*) mock();
    const gmap_dhcp_option_t* expected_option = (const gmap_dhcp_option_t*) mock();
    s_assert_dhcp_client(client, expected_client, file, line);
    s_assert_dhcp_option(option, expected_option, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_client_option_changed(const gmap_dhcp_client_t* client,
                                               const gmap_dhcp_option_t* option,
                                               const char* file,
                                               int line) {
    will_return(s_on_client_option_changed, file);
    will_return(s_on_client_option_changed, line);
    will_return(s_on_client_option_changed, client);
    will_return(s_on_client_option_changed, option);
}

static void s_on_static_address_added(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                      const gmap_dhcp_static_address_t* address,
                                      UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_static_address_t* expected_address = (const gmap_dhcp_static_address_t*) mock();
    s_assert_dhcp_static_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_static_address_added(const gmap_dhcp_static_address_t* address,
                                              const char* file,
                                              int line) {
    will_return(s_on_static_address_added, file);
    will_return(s_on_static_address_added, line);
    will_return(s_on_static_address_added, address);
}
static void s_on_static_address_removed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_static_address_t* address,
                                        UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_static_address_t* expected_address = (const gmap_dhcp_static_address_t*) mock();
    s_assert_dhcp_static_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_static_address_removed(const gmap_dhcp_static_address_t* address,
                                                const char* file,
                                                int line) {
    will_return(s_on_static_address_removed, file);
    will_return(s_on_static_address_removed, line);
    will_return(s_on_static_address_removed, address);
}
static void s_on_static_address_changed(UNUSED const gmap_eth_dev_dhcp_server_t* server,
                                        const gmap_dhcp_static_address_t* address,
                                        UNUSED void* priv) {
    const char* file = (const char*) mock();
    int line = mock();
    const gmap_dhcp_static_address_t* expected_address = (const gmap_dhcp_static_address_t*) mock();
    s_assert_dhcp_static_address(address, expected_address, file, line);
    assert_event_order(file, line);
}
static void _s_expect_on_static_address_changed(const gmap_dhcp_static_address_t* address,
                                                const char* file,
                                                int line) {
    will_return(s_on_static_address_changed, file);
    will_return(s_on_static_address_changed, line);
    will_return(s_on_static_address_changed, address);
}

#define expect_on_client_added(client) _s_expect_on_client_added(client, __FILE__, __LINE__)
#define expect_on_client_removed(client) _s_expect_on_client_removed(client, __FILE__, __LINE__)
#define expect_on_client_changed(client) _s_expect_on_client_changed(client, __FILE__, __LINE__)
#define expect_on_client_address_added(client, address) _s_expect_on_client_address_added(client, address, __FILE__, __LINE__)
#define expect_on_client_address_removed(client, address) _s_expect_on_client_address_removed(client, address, __FILE__, __LINE__)
#define expect_on_client_address_changed(client, address) _s_expect_on_client_address_changed(client, address, __FILE__, __LINE__)
#define expect_on_client_option_added(client, option) _s_expect_on_client_option_added(client, option, __FILE__, __LINE__)
#define expect_on_client_option_removed(client, option) _s_expect_on_client_option_removed(client, option, __FILE__, __LINE__)
#define expect_on_client_option_changed(client, option) _s_expect_on_client_option_changed(client, option, __FILE__, __LINE__)
#define expect_on_static_address_added(address) _s_expect_on_static_address_added(address, __FILE__, __LINE__)
#define expect_on_static_address_removed(address) _s_expect_on_static_address_removed(address, __FILE__, __LINE__)
#define expect_on_static_address_changed(address) _s_expect_on_static_address_changed(address, __FILE__, __LINE__)


static const gmap_dhcp_server_cbs_t s_server_cbs = {
    .on_client_added = s_on_client_added,
    .on_client_removed = s_on_client_removed,
    .on_client_changed = s_on_client_changed,
    .on_client_address_added = s_on_client_address_added,
    .on_client_address_removed = s_on_client_address_removed,
    .on_client_address_changed = s_on_client_address_changed,
    .on_client_option_added = s_on_client_option_added,
    .on_client_option_removed = s_on_client_option_removed,
    .on_client_option_changed = s_on_client_option_changed,
    .on_static_address_added = s_on_static_address_added,
    .on_static_address_removed = s_on_static_address_removed,
    .on_static_address_changed = s_on_static_address_changed,
};

static const gmap_dhcp_client_t s_mock_client_1 = {
    .index = 1u,
    .path = "DHCPv4Server.Pool.1.Client.1.",
    .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
    .chaddr = "0a:0B:0c:0D:EF:01",
    .active = true,
};

static void s_util_delete_instance(const char* template,
                                   const char* name,
                                   uint32_t index) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_set_attr(&trans, amxd_tattr_change_priv, true);

    amxd_trans_select_pathf(&trans, "%s", template);
    amxd_trans_del_inst(&trans, index, name);

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_modify_client(uint32_t pool,
                                 uint32_t client,
                                 const char* new_chaddr,
                                 int new_active,
                                 const char* new_future) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".Client.%" PRIu32 ".",
                            pool, client);
    if(new_chaddr != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "Chaddr", new_chaddr);
    }
    if(new_active >= 0) {
        amxd_trans_set_value(bool, &trans, "Active", new_active != 0);
    }
    if(new_future != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "FutureField", new_future);
    }

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_create_client_addr_opt(uint32_t pool,
                                          uint32_t client,
                                          const char* ip,
                                          amxc_ts_t* ts,
                                          const char* futurefield) {
    amxd_trans_t trans;
    amxc_ts_t ts_now;

    amxd_trans_init(&trans);
    if(ts == NULL) {
        assert_success(amxc_ts_now(&ts_now));
        ts = &ts_now;
    }

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".Client.%" PRIu32 ".IPv4Address.",
                            pool, client);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(cstring_t, &trans, "IPAddress", ip);
    amxd_trans_set_value(amxc_ts_t, &trans, "LeaseTimeRemaining", ts);
    if(futurefield != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "FutureField", futurefield);
    }

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

inline static void s_util_create_client_addr(uint32_t pool,
                                             uint32_t client,
                                             const char* ip) {
    s_util_create_client_addr_opt(pool, client, ip, NULL, NULL);
}

static void s_util_modifiy_client_addr_opt(uint32_t pool,
                                           uint32_t client,
                                           uint32_t address,
                                           const char* ip,
                                           int isstatic,
                                           int ts_offset,
                                           const char* futurefield) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".Client.%" PRIu32 ".IPv4Address.%" PRIu32 ".",
                            pool, client, address);
    if(ip != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "IPAddress", ip);
    }
    if(ts_offset != 0) {
        amxc_ts_t ts_now;
        assert_success(amxc_ts_now(&ts_now));
        ts_now.sec += ts_offset;
        amxd_trans_set_value(amxc_ts_t, &trans, "LeaseTimeRemaining", &ts_now);
    }
    if(futurefield != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "FutureField", futurefield);
    }
    if(isstatic >= 0) {
        amxd_trans_set_value(bool, &trans, "IsStatic", isstatic != 0);
    }

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_create_client_option(uint32_t pool,
                                        uint32_t client,
                                        uint32_t tag,
                                        const char* value) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".Client.%" PRIu32 ".Option.",
                            pool, client);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(uint32_t, &trans, "Tag", tag);
    amxd_trans_set_value(cstring_t, &trans, "Value", value);

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_modify_client_option(uint32_t pool,
                                        uint32_t client,
                                        uint32_t option,
                                        int new_tag,
                                        const char* new_value) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".Client.%" PRIu32 ".Option.%" PRIu32 ".",
                            pool, client, option);
    if(new_tag >= 0) {
        amxd_trans_set_value(uint32_t, &trans, "Tag", new_tag);
    }
    if(new_value != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "Value", new_value);
    }

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_create_static_address(uint32_t pool,
                                         const char* chaddr,
                                         const char* ipaddr,
                                         bool enable) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".StaticAddress.",
                            pool);
    amxd_trans_add_inst(&trans, 0, NULL);
    amxd_trans_set_value(cstring_t, &trans, "Chaddr", chaddr);
    amxd_trans_set_value(cstring_t, &trans, "Yiaddr", ipaddr);
    amxd_trans_set_value(bool, &trans, "Enable", enable);

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}

static void s_util_modify_static_address(uint32_t pool,
                                         uint32_t static_address,
                                         const char* new_chaddr,
                                         const char* new_ipaddr,
                                         int new_enable) {
    amxd_trans_t trans;

    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);

    amxd_trans_select_pathf(&trans,
                            "DHCPv4Server.Pool.%" PRIu32 ".StaticAddress.%" PRIu32 ".",
                            pool, static_address);
    if(new_chaddr != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "Chaddr", new_chaddr);
    }
    if(new_ipaddr != NULL) {
        amxd_trans_set_value(cstring_t, &trans, "Yiaddr", new_ipaddr);
    }
    if(new_enable >= 0) {
        amxd_trans_set_value(bool, &trans, "Enable", new_enable != 0);
    }

    assert_success(amxd_trans_apply(&trans, amxut_bus_dm()));
    amxd_trans_clean(&trans);
}


int test_gmap_eth_dev_dhcp_server_setup(void** state) {
    int result = test_setup_without_component_init(state);
    if(result == 0) {
        s_init_event_order();
        amxut_dm_load_odl("dhcpv4-dm.odl");
        amxut_bus_handle_events();
    }
    return result;
}

int test_gmap_eth_dev_dhcp_server_setup_server(UNUSED void** state) {
    int result = test_gmap_eth_dev_dhcp_server_setup(state);
    if(result == 0) {
        gmap_eth_dev_dhcp_server_t* server = NULL;

        assert_null(*state);

        // GIVEN a dhcp server
        gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &s_server_cbs, NULL);
        assert_non_null(server);
        amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");

        // WHEN subscribed for a specific pool
        gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");

        *state = server;
    }
    return result;
}

int test_gmap_eth_dev_dhcp_server_teardown(void** state) {
    s_clean_event_order();

    return test_teardown_without_component_cleanup(state);
}

int test_gmap_eth_dev_dhcp_server_teardown_server(void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;
    if(*state != NULL) {
        amxut_bus_handle_events();

        server = (gmap_eth_dev_dhcp_server_t*) *state;
        *state = NULL;

        gmap_eth_dev_dhcp_server_delete(&server);
        assert_null(server);
    }

    return test_gmap_eth_dev_dhcp_server_teardown(state);
}

void test_gmap_eth_dev_dhcp_server__client_add(UNUSED void** state) {
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_remove(UNUSED void** state) {
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN the client is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_client_removed(&s_mock_client_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_other_pool(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &s_server_cbs, NULL);
    assert_non_null(server);
    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-pool-2.odl");

    // WHEN subscribed for a specific pool
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.2.");

    // AND a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT no callback is called for the client added to a different pool.
    /* expect_on_client_added(&s_mock_client_1); */
    amxut_bus_handle_events();

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);
}

void test_gmap_eth_dev_dhcp_server__lease_add(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");
    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_change_address(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1a = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_address_t mock_addr_1b = {
        .index = 1,
        .ip_address = "192.168.1.100",
        .is_static = false,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1a);
    amxut_bus_handle_events();

    // WHEN the address is modified
    s_util_modifiy_client_addr_opt(1, 1, 1, "192.168.1.100", -1, 0, NULL);

    // EXPECT the correct callback is executed
    expect_on_client_address_removed(&s_mock_client_1, &mock_addr_1a);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_change_other(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the address modified
    s_util_modifiy_client_addr_opt(1, 1, 1, NULL, -1, 10, "value");

    // EXPECT no callback is executed.
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_remove(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the address is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.1.IPv4Address.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_client_address_removed(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__option_add(UNUSED void** state) {
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 12u,
        .value = "SOME_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 12u, "SOME_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__option_remove(UNUSED void** state) {
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 56u,
        .value = "ANOTHER_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 56u, "ANOTHER_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();

    // WHEN the option is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.1.Option.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_client_option_removed(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__option_change_value(UNUSED void** state) {
    const gmap_dhcp_option_t mock_option_1a = {
        .index = 1,
        .tag = 56u,
        .value = "INITIAL_VALUE",
    };
    const gmap_dhcp_option_t mock_option_1b = {
        .index = 1,
        .tag = 56u,
        .value = "ANOTHER_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 56u, "INITIAL_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1a);
    amxut_bus_handle_events();

    // WHEN the option value is changed
    s_util_modify_client_option(1, 1, 1, -1, "ANOTHER_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_changed(&s_mock_client_1, &mock_option_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__option_change_tag(UNUSED void** state) {
    const gmap_dhcp_option_t mock_option_1a = {
        .index = 1,
        .tag = 56u,
        .value = "ANOTHER_VALUE",
    };
    const gmap_dhcp_option_t mock_option_1b = {
        .index = 1,
        .tag = 12u,
        .value = "NEW_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 56u, "ANOTHER_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1a);
    amxut_bus_handle_events();

    // WHEN the option is changed
    s_util_modify_client_option(1, 1, 1, 12, "NEW_VALUE");

    // EXPECT the correct callbacks are executed
    // Since the Tag is modified, this should be handled as atomically removing
    // a tag and adding a different one.
    expect_on_client_option_removed(&s_mock_client_1, &mock_option_1a);
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_remove_with_lease_and_option(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 12u,
        .value = "SOME_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 12u, "SOME_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();

    // WHEN the client is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_client_address_removed(&s_mock_client_1, &mock_addr_1);
    expect_on_client_option_removed(&s_mock_client_1, &mock_option_1);
    expect_on_client_removed(&s_mock_client_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_modify_chaddr_with_lease_and_option(UNUSED void** state) {
    const gmap_dhcp_client_t mock_client_1b = {
        .index = 1u,
        .path = "DHCPv4Server.Pool.1.Client.1.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
        .chaddr = "DD:EE:AA:DD:00:01",
        .active = true,
    };
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 12u,
        .value = "SOME_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 12u, "SOME_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();

    // WHEN the client MAC address is modified
    s_util_modify_client(1, 1, "DD:EE:AA:DD:00:01", -1, NULL);

    // EXPECT the correct callbacks are executed
    expect_on_client_removed(&s_mock_client_1);
    expect_on_client_added(&mock_client_1b);
    expect_on_client_option_added(&mock_client_1b, &mock_option_1);
    expect_on_client_address_added(&mock_client_1b, &mock_addr_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_modify_active_with_lease_and_option(UNUSED void** state) {
    const gmap_dhcp_client_t mock_client_1b = {
        .index = 1u,
        .path = "DHCPv4Server.Pool.1.Client.1.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
        .chaddr = "0a:0B:0c:0D:EF:01",
        .active = false,
    };
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 12u,
        .value = "SOME_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 12u, "SOME_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();

    // WHEN the client MAC address is modified
    s_util_modify_client(1, 1, NULL, 0, NULL);

    // EXPECT the correct callbacks are executed
    expect_on_client_changed(&mock_client_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__client_modify_other_with_lease_and_option(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_option_t mock_option_1 = {
        .index = 1,
        .tag = 12u,
        .value = "SOME_VALUE",
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // WHEN an option is added to the client
    s_util_create_client_option(1, 1, 12u, "SOME_VALUE");

    // EXPECT the correct callback is executed
    expect_on_client_option_added(&s_mock_client_1, &mock_option_1);
    amxut_bus_handle_events();

    // WHEN the client MAC address is modified
    s_util_modify_client(1, 1, NULL, -1, "other value");

    // EXPECT no callback is executed
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__static_addr_add(UNUSED void** state) {
    const gmap_dhcp_static_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a static address is added
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_addr_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__static_addr_remove(UNUSED void** state) {
    const gmap_dhcp_static_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a static address is added
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the static address is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_static_address_removed(&mock_addr_1);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__static_addr_modify_chaddr(UNUSED void** state) {
    const gmap_dhcp_static_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    const gmap_dhcp_static_address_t mock_addr_1b = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "01:45:67:51:a4:B5",
        .enable = true,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a static address is added
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the static address is removed again
    s_util_modify_static_address(1, 1, "01:45:67:51:a4:B5", NULL, -1);

    // EXPECT the correct callback is executed
    expect_on_static_address_removed(&mock_addr_1);
    expect_on_static_address_added(&mock_addr_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__static_addr_modify_ipaddr(UNUSED void** state) {
    const gmap_dhcp_static_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    const gmap_dhcp_static_address_t mock_addr_1b = {
        .index = 1,
        .ip_address = "192.168.1.146",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a static address is added
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the static address is removed again
    s_util_modify_static_address(1, 1, NULL, "192.168.1.146", -1);

    // EXPECT the correct callback is executed
    expect_on_static_address_removed(&mock_addr_1);
    expect_on_static_address_added(&mock_addr_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__static_addr_modify_enable(UNUSED void** state) {
    const gmap_dhcp_static_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = true,
    };
    const gmap_dhcp_static_address_t mock_addr_1b = {
        .index = 1,
        .ip_address = "192.168.1.183",
        .mac_address = "00:e0:4c:36:10:E3",
        .enable = false,
    };
    // GIVEN a dhcp server (from setup function)

    // WHEN a static address is added
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_addr_1);
    amxut_bus_handle_events();

    // WHEN the static address is removed again
    s_util_modify_static_address(1, 1, NULL, NULL, 0);

    // EXPECT the correct callback is executed
    expect_on_static_address_changed(&mock_addr_1b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__remove_pool(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &s_server_cbs, NULL);
    assert_non_null(server);
    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");

    // WHEN subscribed for a specific pool
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");

    // AND a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // WHEN the pool is no longer listened to
    gmap_eth_dev_dhcp_server_remove_pool(server, "DHCPv4Server.Pool.1.");

    // AND the client is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.", NULL, 1);

    // EXPECT no callback is executed
    /* expect_on_client_removed(&s_mock_client_1); */
    amxut_bus_handle_events();

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);
}

void test_gmap_eth_dev_dhcp_server__inital_setup(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;

    const gmap_dhcp_client_t client_1 = {
        .index = 2,
        .path = "DHCPv4Server.Pool.1.Client.2.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.2.",
        .chaddr = "0a:0B:0c:0D:EF:02",
        .active = true
    };
    const gmap_dhcp_client_t client_2 = {
        .index = 1,
        .path = "DHCPv4Server.Pool.1.Client.1.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
        .chaddr = "0a:0B:0c:0D:EF:01",
        .active = true
    };
    const gmap_dhcp_client_t client_3 = {
        .index = 3,
        .path = "DHCPv4Server.Pool.1.Client.3.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.3.",
        .chaddr = "00:E0:4c:36:10:e3",
        .active = true
    };
    const gmap_dhcp_option_t options[] = {
        {.index = 7, .tag = 57, .value = "0240"},
        {.index = 4, .tag = 54, .value = "c0a80101"},
        {.index = 1, .tag = 50, .value = "c0a801b7"},
        {.index = 5, .tag = 61, .value = "0100e04c3610e3"},
        {.index = 2, .tag = 53, .value = "03"},
        {.index = 6, .tag = 55, .value = "0102060c0f1a1c79032128292a77f9fc11"},
        {.index = 3, .tag = 12, .value = "77696c6c656d7063"},
        { }
    };
    const gmap_dhcp_address_t address_1 = {.index = 1, .ip_address = "192.168.1.183", .is_static = true};
    const gmap_dhcp_client_t client_4 = {
        .index = 4,
        .path = "DHCPv4Server.Pool.1.Client.4.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.4.",
        .chaddr = "12:ab:34:cd:56:ef",
        .active = true
    };
    const gmap_dhcp_option_t option_4 = {.index = 1, .tag = 77, .value = "6d7975736572636c617373"};
    const gmap_dhcp_address_t address_4 = {.index = 1, .ip_address = "192.168.1.123", .is_static = false};
    const gmap_dhcp_static_address_t static_addresses[] = {
        /* Note the differing casing on the MAC address, yet it is picked up as the right static address */
        {.index = 1, .ip_address = "192.168.1.183", .mac_address = "00:e0:4c:36:10:E3", .enable = true},
        {.index = 2, .ip_address = "192.168.1.1", .mac_address = "01:02:03:04:05:01", .enable = true},
        {.index = 3, .ip_address = "192.168.1.2", .mac_address = "01:02:03:04:04:04", .enable = true},
        {.index = 5, .ip_address = "192.168.1.4", .mac_address = "01:02:03:04:05:04", .enable = false},
        {.index = 4, .ip_address = "192.168.40.4", .mac_address = "01:02:03:04:05:03", .enable = true},
        { }
    };

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &s_server_cbs, NULL);
    assert_non_null(server);
    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-pool-2.odl");

    // AND some clients with options, leases and static addresses
    amxut_dm_load_odl("dhcpv4-mockdata-client-in-pool2.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client2.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-normal.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-static-no-lease.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-userclassid.odl");

    amxut_bus_handle_events();

    // EXPECT the following events
    // Note that items are not necessarily handled in the declared order above.
    expect_on_client_added(&client_1);
    expect_on_client_added(&client_2);
    expect_on_client_added(&client_4);
    expect_on_client_option_added(&client_4, &option_4);
    expect_on_client_address_added(&client_4, &address_4);
    expect_on_client_added(&client_3);
    for(const gmap_dhcp_option_t* opt = options; opt->index != 0; ++opt) {
        expect_on_client_option_added(&client_3, opt);
    }
    expect_on_client_address_added(&client_3, &address_1);
    for(const gmap_dhcp_static_address_t* stat = static_addresses; stat->index != 0; ++stat) {
        expect_on_static_address_added(stat);
    }

    // WHEN subscribed for a specific pool
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);
}

void test_gmap_eth_dev_dhcp_server__lease_is_static_add_delete(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = true,
    };
    const gmap_dhcp_address_t mock_addr_d = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_static_address_t mock_static_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = true
    };
    const gmap_dhcp_static_address_t mock_static_d = {
        .index = 2,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = false
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN a client with its address is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is added (note the different casing)
    s_util_create_static_address(1, "0A:0b:0c:0D:ef:01", "192.168.1.2", true);

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_static_e);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is removed
    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress.", NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_d);
    expect_on_static_address_removed(&mock_static_e);
    amxut_bus_handle_events();

    // WHEN a disabled matching static address is added
    s_util_create_static_address(1, "0A:0b:0c:0D:ef:01", "192.168.1.2", false);

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_static_d);
    amxut_bus_handle_events();

    // WHEN a disabled matching static address is removed
    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress.", NULL, 2);

    // EXPECT the correct callback is executed
    expect_on_static_address_removed(&mock_static_d);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_is_static_enable_disable(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = true,
    };
    const gmap_dhcp_address_t mock_addr_d = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_static_address_t mock_static_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = true
    };
    const gmap_dhcp_static_address_t mock_static_d = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = false
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN a client with its address is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is added (note the different casing)
    s_util_create_static_address(1, "0A:0b:0c:0D:ef:01", "192.168.1.2", true);

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_static_e);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is disabled
    s_util_modify_static_address(1, 1, NULL, NULL, 0);

    // EXPECT the correct callback is executed
    expect_on_static_address_changed(&mock_static_d);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is enabled
    s_util_modify_static_address(1, 1, NULL, NULL, 1);

    // EXPECT the correct callback is executed
    expect_on_static_address_changed(&mock_static_e);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_is_static_modify(UNUSED void** state) {
    const gmap_dhcp_address_t mock_addr_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = true,
    };
    const gmap_dhcp_address_t mock_addr_d = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_static_address_t mock_static_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = true
    };
    const gmap_dhcp_static_address_t mock_static_d = {
        .index = 1,
        .ip_address = "192.168.1.123",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = true
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN a client with its address is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is added (note the different casing)
    s_util_create_static_address(1, "0A:0b:0c:0D:ef:01", "192.168.1.2", true);

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_static_e);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is disabled
    s_util_modify_static_address(1, 1, NULL, "192.168.1.123", -1);

    // EXPECT the correct callback is executed
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_d);
    expect_on_static_address_removed(&mock_static_e);
    expect_on_static_address_added(&mock_static_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is enabled
    s_util_modify_static_address(1, 1, NULL, "192.168.1.2", -1);

    // EXPECT the correct callback is executed
    expect_on_static_address_removed(&mock_static_d);
    expect_on_static_address_added(&mock_static_e);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_is_static_modify_client(UNUSED void** state) {
    const gmap_dhcp_client_t mock_client_d = {
        .index = 1u,
        .path = "DHCPv4Server.Pool.1.Client.1.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
        .chaddr = "DE:AD:0c:0D:EF:01",
        .active = true,
    };
    const gmap_dhcp_address_t mock_addr_e = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = true,
    };
    const gmap_dhcp_address_t mock_addr_d = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_static_address_t mock_static = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .mac_address = "0A:0b:0c:0D:ef:01",
        .enable = true
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN a client with its address is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    s_util_create_client_addr(1, 1, "192.168.1.2");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN an enabled matching static address is added (note the different casing)
    s_util_create_static_address(1, "0A:0b:0c:0D:ef:01", "192.168.1.2", true);

    // EXPECT the correct callback is executed
    expect_on_static_address_added(&mock_static);
    expect_on_client_address_changed(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();

    // WHEN the client is modified
    s_util_modify_client(1, 1, "DE:AD:0c:0D:EF:01", -1, NULL);

    // EXPECT the correct callback is executed
    expect_on_client_removed(&s_mock_client_1);
    expect_on_client_added(&mock_client_d);
    expect_on_client_address_added(&mock_client_d, &mock_addr_d);
    amxut_bus_handle_events();

    // WHEN the client is reverted
    s_util_modify_client(1, 1, "0a:0B:0c:0D:EF:01", -1, NULL);

    // EXPECT the correct callback is executed
    expect_on_client_removed(&mock_client_d);
    expect_on_client_added(&s_mock_client_1);
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_e);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__lease_is_static_multiple_addresses(UNUSED void** state) {
    const gmap_dhcp_static_address_t static_addresses_initial[] = {
        {.index = 1, .ip_address = "192.168.1.4", .mac_address = "0A:0b:0c:0D:ef:03", .enable = true},
        {.index = 2, .ip_address = "192.168.1.2", .mac_address = "0A:0b:0c:0D:ef:01", .enable = true},
        {.index = 3, .ip_address = "192.168.1.3", .mac_address = "0A:0b:0c:0D:ef:02", .enable = true},
        {.index = 4, .ip_address = "192.168.1.5", .mac_address = "0A:0b:0c:0D:ef:04", .enable = true},
        {.index = 5, .ip_address = "192.168.1.2", .mac_address = "0A:0b:0c:0D:ef:01", .enable = true},
        {.index = 6, .ip_address = "192.168.1.3", .mac_address = "0A:0b:0c:0D:ef:02", .enable = false},
        {.index = 7, .ip_address = "192.168.1.6", .mac_address = "0A:0b:0c:0D:ef:05", .enable = true},
        { }
    };

    const gmap_dhcp_client_t mock_client_no_opt = {
        .index = 1u,
        .path = "DHCPv4Server.Pool.1.Client.1.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.1.",
        .chaddr = "00:e0:4C:36:10:e3",
        .active = true,
    };
    const gmap_dhcp_address_t mock_client_no_opt_addr = {
        .index = 1u,
        .ip_address = "192.168.1.183",
        .is_static = false,
    };

    const gmap_dhcp_client_t mock_client_1 = {
        .index = 2u,
        .path = "DHCPv4Server.Pool.1.Client.2.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.2.",
        .chaddr = "0a:0B:0c:0D:EF:01",
        .active = true,
    };

    const gmap_dhcp_address_t mock_client_1_addr_s = {
        .index = 1u,
        .ip_address = "192.168.1.2",
        .is_static = true,
    };

    const gmap_dhcp_address_t mock_client_1_addr_d = {
        .index = 1u,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };

    const gmap_dhcp_client_t mock_client_2 = {
        .index = 3u,
        .path = "DHCPv4Server.Pool.1.Client.3.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.3.",
        .chaddr = "0a:0B:0c:0D:EF:02",
        .active = true,
    };

    const gmap_dhcp_address_t mock_client_2_addr_s = {
        .index = 1u,
        .ip_address = "192.168.1.3",
        .is_static = true,
    };

    const gmap_dhcp_address_t mock_client_2_addr_d = {
        .index = 1u,
        .ip_address = "192.168.1.3",
        .is_static = false,
    };

    // GIVEN a dhcp server (from setup function)
    //       With several static addresses added to it.
    for(const gmap_dhcp_static_address_t* static_addr = static_addresses_initial;
        static_addr->index > 0;
        ++static_addr) {
        s_util_create_static_address(1, static_addr->mac_address, static_addr->ip_address, static_addr->enable);
        // EXPECT the correct callback is executed
        expect_on_static_address_added(static_addr);
    }

    // AND some clients with addresses
    amxut_dm_load_odl("dhcpv4-mockdata-no-options.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client2.odl");

    expect_on_client_added(&mock_client_no_opt);
    expect_on_client_address_added(&mock_client_no_opt, &mock_client_no_opt_addr);
    expect_on_client_added(&mock_client_1);
    expect_on_client_added(&mock_client_2);
    amxut_bus_handle_events();

    // WHEN an address matching one of the statics is added
    s_util_create_client_addr(1u, 2u, "192.168.1.2");
    expect_on_client_address_added(&mock_client_1, &mock_client_1_addr_s);
    amxut_bus_handle_events();

    // EXPECT that address to remain static until the last static address entry is removed.
    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress", NULL, 2);
    expect_on_static_address_removed(&static_addresses_initial[1]);
    amxut_bus_handle_events();

    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress", NULL, 5);
    expect_on_client_address_changed(&mock_client_1, &mock_client_1_addr_d);
    expect_on_static_address_removed(&static_addresses_initial[4]);
    amxut_bus_handle_events();

    // WHEN an address matching one of the statics is added
    s_util_create_client_addr(1u, 3u, "192.168.1.3");
    expect_on_client_address_added(&mock_client_2, &mock_client_2_addr_s);
    amxut_bus_handle_events();

    // EXPECT that address to remain static until the last static address entry
    //        is removed, even if a disabled entry remains.
    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress", NULL, 3);
    expect_on_client_address_changed(&mock_client_2, &mock_client_2_addr_d);
    expect_on_static_address_removed(&static_addresses_initial[2]);
    amxut_bus_handle_events();

    s_util_delete_instance("DHCPv4Server.Pool.1.StaticAddress", NULL, 6);
    expect_on_static_address_removed(&static_addresses_initial[5]);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__bad_args(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;

    assert_null(*state);

    gmap_eth_dev_dhcp_server_new(NULL, amxut_bus_ctx(), &s_server_cbs, NULL);
    gmap_eth_dev_dhcp_server_new(&server, NULL, &s_server_cbs, NULL);
    assert_null(*state);
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), NULL, NULL);
    assert_null(*state);

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &s_server_cbs, NULL);
    assert_non_null(server);

    gmap_eth_dev_dhcp_server_add_pool(NULL, "DHCPv4Server.Pool.1.");
    /* Pool doesn't exist */
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.9000.");
    gmap_eth_dev_dhcp_server_add_pool(server, "");
    gmap_eth_dev_dhcp_server_add_pool(server, NULL);

    gmap_eth_dev_dhcp_server_remove_pool(NULL, "DHCPv4Server.Pool.1.");
    /* Pool doesn't exist and wasn't (partially) registered. */
    gmap_eth_dev_dhcp_server_remove_pool(server, "DHCPv4Server.Pool.3300.");
    gmap_eth_dev_dhcp_server_remove_pool(server, "");
    gmap_eth_dev_dhcp_server_remove_pool(server, NULL);

    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");

    amxut_bus_handle_events();

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);

    gmap_eth_dev_dhcp_server_delete(NULL);
}

void test_gmap_eth_dev_dhcp_server__no_cbs(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;
    const gmap_dhcp_server_cbs_t null_cbs = { 0 };

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &null_cbs, NULL);
    assert_non_null(server);
    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-pool-2.odl");

    // AND some clients with options, leases and static addresses
    amxut_dm_load_odl("dhcpv4-mockdata-client-in-pool2.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-client2.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-normal.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-static-address.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-static-no-lease.odl");
    amxut_dm_load_odl("dhcpv4-mockdata-userclassid.odl");

    amxut_bus_handle_events();

    // EXPECT no event handlers are called, but the system doesn't error out either.

    // WHEN subscribed for a specific pool
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");
    amxut_bus_handle_events();

    // WHEN other events come in
    amxut_dm_load_odl("dhcpv4-mockdata-vendorclass.odl");
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.", NULL, 3);

    // EXPECT no event handlers are called, but the system doesn't error out either.
    amxut_bus_handle_events();

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);
}

typedef struct _s_foreach_address_priv {
    const gmap_dhcp_client_t* client;
    const gmap_dhcp_address_t* addresses[50];
} s_foreach_address_priv_t;

static void s_store_client_added(const gmap_eth_dev_dhcp_server_t* server,
                                 const gmap_dhcp_client_t* client,
                                 void* priv) {
    assert_non_null(client);
    assert_non_null(priv);
    s_on_client_added(server, client, priv);
    ((s_foreach_address_priv_t*) priv)->client = client;
}
static void s_clear_client_removed(const gmap_eth_dev_dhcp_server_t* server,
                                   const gmap_dhcp_client_t* client,
                                   void* priv) {
    assert_non_null(client);
    assert_non_null(priv);
    s_on_client_removed(server, client, priv);
    assert_ptr_equal(*((const gmap_dhcp_client_t**) priv), client);
    ((s_foreach_address_priv_t*) priv)->client = NULL;
}
static void s_append_on_client_address(UNUSED const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_address_t* address,
                                       void* priv) {
    s_foreach_address_priv_t* data = priv;
    const size_t max_addresses = sizeof(data->addresses) / sizeof(data->addresses[0]);
    const gmap_dhcp_address_t** ptr = NULL;

    assert_non_null(data);
    for(size_t i = 0; i < max_addresses; ++i) {
        if(data->addresses[i] == NULL) {
            ptr = &data->addresses[i];
            break;
        }
    }
    assert_non_null(ptr);
    *ptr = address;
}
static void s_foreach_address_on_client_address_added(const gmap_eth_dev_dhcp_server_t* server,
                                                      const gmap_dhcp_client_t* client,
                                                      const gmap_dhcp_address_t* address,
                                                      bool recent,
                                                      void* priv) {
    s_on_client_address_added(server, client, address, recent, priv);
    gmap_eth_dev_dhcp_server_client_foreach_address(client, s_append_on_client_address, priv);
}
static void s_foreach_address_on_client_address_removed(const gmap_eth_dev_dhcp_server_t* server,
                                                        const gmap_dhcp_client_t* client,
                                                        const gmap_dhcp_address_t* address,
                                                        bool replaced,
                                                        void* priv) {
    s_on_client_address_removed(server, client, address, replaced, priv);
    gmap_eth_dev_dhcp_server_client_foreach_address(client, s_append_on_client_address, priv);
}
static void _assert_address_list(const gmap_dhcp_address_t** expected,
                                 const s_foreach_address_priv_t* actual,
                                 const char* file,
                                 int line) {
    const size_t max_addresses = sizeof(actual->addresses) / sizeof(actual->addresses[0]);

    assert_non_null(expected);
    assert_non_null(actual);

    for(size_t i = 0; i < max_addresses; ++i, ++expected) {
        s_assert_dhcp_address(actual->addresses[i], *expected, file, line);
        if(*expected == NULL) {
            break;
        }
    }
}
#define s_assert_address_list(expected, actual) _assert_address_list(expected, actual, __FILE__, __LINE__)

void test_gmap_eth_dev_dhcp_server__client_foreach_address(UNUSED void** state) {
    gmap_eth_dev_dhcp_server_t* server = NULL;
    const gmap_dhcp_server_cbs_t cbs = {
        .on_client_added = s_store_client_added,
        .on_client_removed = s_clear_client_removed,
        .on_client_address_added = s_foreach_address_on_client_address_added,
        .on_client_address_removed = s_foreach_address_on_client_address_removed,
    };
    const gmap_dhcp_address_t mock_addr_1 = {
        .index = 1,
        .ip_address = "192.168.1.2",
        .is_static = false,
    };
    const gmap_dhcp_address_t mock_addr_2 = {
        .index = 2,
        .ip_address = "192.168.1.3",
        .is_static = false,
    };
    const gmap_dhcp_address_t* addr_list_e[] = {
        NULL
    };
    const gmap_dhcp_address_t* addr_list_1[] = {
        &mock_addr_1,
        NULL
    };
    const gmap_dhcp_address_t* addr_list_2[] = {
        &mock_addr_2,
        NULL
    };
    const gmap_dhcp_address_t* addr_list_12[] = {
        &mock_addr_1,
        &mock_addr_2,
        NULL
    };
    s_foreach_address_priv_t priv = { 0 };

    // GIVEN a dhcp server
    gmap_eth_dev_dhcp_server_new(&server, amxut_bus_ctx(), &cbs, &priv);
    assert_non_null(server);
    amxut_dm_load_odl("dhcpv4-mockdata-pool-1.odl");
    gmap_eth_dev_dhcp_server_add_pool(server, "DHCPv4Server.Pool.1.");

    // WHEN a client is added
    amxut_dm_load_odl("dhcpv4-mockdata-client1.odl");

    // EXPECT the correct callback is executed
    expect_on_client_added(&s_mock_client_1);
    amxut_bus_handle_events();

    // EXPECT the address list to be empty
    assert_non_null(priv.client);
    gmap_eth_dev_dhcp_server_client_foreach_address(priv.client, s_append_on_client_address, &priv);
    s_assert_address_list(addr_list_e, &priv);
    memset(&priv.addresses, 0, sizeof(priv.addresses));

    // WHEN a lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.2");
    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // EXPECT the address to be included during the callback
    s_assert_address_list(addr_list_1, &priv);
    memset(&priv.addresses, 0, sizeof(priv.addresses));

    // WHEN another lease is added to the client
    s_util_create_client_addr(1, 1, "192.168.1.3");
    // EXPECT the correct callback is executed
    expect_on_client_address_added(&s_mock_client_1, &mock_addr_2);
    amxut_bus_handle_events();

    // EXPECT the address to be included during the callback
    s_assert_address_list(addr_list_12, &priv);
    memset(&priv.addresses, 0, sizeof(priv.addresses));

    // WHEN the address is removed again
    s_util_delete_instance("DHCPv4Server.Pool.1.Client.1.IPv4Address.", NULL, 1);
    // EXPECT the correct callback is executed
    expect_on_client_address_removed(&s_mock_client_1, &mock_addr_1);
    amxut_bus_handle_events();

    // EXPECT the address to NOT included during the callback
    s_assert_address_list(addr_list_2, &priv);
    memset(&priv.addresses, 0, sizeof(priv.addresses));

    gmap_eth_dev_dhcp_server_delete(&server);
    assert_null(server);
}


static const gmap_dhcp_client_t mock_silent_client = {
    .index = 99u,
    .path = "DHCPv4Server.Pool.1.Client.99.",
    .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.99.",
    .chaddr = "42:82:34:81:59:0a",
    .active = true,
};
static const gmap_dhcp_option_t mock_silent_option_1 = {
    .index = 1,
    .tag = 4u,
    .value = "Value 4",
};
static const gmap_dhcp_option_t mock_silent_option_2 = {
    .index = 2,
    .tag = 52u,
    .value = "Value 52",
};
static const gmap_dhcp_address_t mock_silent_addr_1 = {
    .index = 1u,
    .ip_address = "10.0.1.45",
    .is_static = false,
};
static const gmap_dhcp_address_t mock_silent_addr_2 = {
    .index = 2u,
    .ip_address = "10.0.2.33",
    .is_static = false,
};

static void s_create_silent_lease(amxd_object_t* client,
                                  const char* ipaddr) {
    amxc_var_t params;
    amxd_object_t* templ;
    amxd_object_t* obj = NULL;

    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    templ = amxd_object_get_child(client, "IPv4Address");
    assert_non_null(templ);

    amxc_var_add_key(cstring_t, &params, "IPAddress", ipaddr);
    assert_success(amxd_object_add_instance(&obj, templ, NULL, 0, &params));
    assert_non_null(obj);

    amxc_var_clean(&params);
}

static void s_create_silent_option(amxd_object_t* client,
                                   uint32_t tag,
                                   const char* value) {
    amxc_var_t params;
    amxd_object_t* templ;
    amxd_object_t* obj = NULL;

    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    templ = amxd_object_get_child(client, "Option");
    assert_non_null(templ);

    amxc_var_add_key(uint32_t, &params, "Tag", tag);
    amxc_var_add_key(cstring_t, &params, "Value", value);
    assert_success(amxd_object_add_instance(&obj, templ, NULL, 0, &params));
    assert_non_null(obj);

    amxc_var_clean(&params);
}

static amxd_object_t* s_create_silent_client(void) {
    amxc_var_t params;
    amxd_object_t* templ;
    amxd_object_t* client = NULL;

    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    templ = amxd_dm_findf(amxut_bus_dm(), "DHCPv4Server.Pool.1.Client.");
    assert_non_null(templ);

    amxc_var_add_key(cstring_t, &params, "Chaddr", "42:82:34:81:59:0a");
    amxc_var_add_key(bool, &params, "Active", true);
    assert_success(amxd_object_add_instance(&client, templ, "no_event", 99, &params));
    assert_non_null(client);

    s_create_silent_lease(client, "10.0.1.45");
    s_create_silent_lease(client, "10.0.2.33");

    s_create_silent_option(client, 4, "Value 4");
    s_create_silent_option(client, 52, "Value 52");

    amxc_var_clean(&params);
    return client;
}

void test_gmap_eth_dev_dhcp_server__fetch_client_after_unknown_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;
    const gmap_dhcp_client_t mock_silent_client_mod = {
        .index = 99u,
        .path = "DHCPv4Server.Pool.1.Client.99.",
        .tr181_path = "Device.DHCPv4.Server.Pool.1.Client.99.",
        .chaddr = "42:82:34:81:60:0a",
        .active = true,
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client is modified
    s_util_modify_client(1, client->index, "42:82:34:81:60:0a", -1, NULL);

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client_mod);
    expect_on_client_option_added(&mock_silent_client_mod, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client_mod, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client_mod, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client_mod, &mock_silent_addr_2);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_after_unknown_addr_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;

    // GIVEN a dhcp server (from setup function)

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is modified
    s_util_modifiy_client_addr_opt(1, client->index, 1, NULL, -1, -1, "Another value");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_after_unknown_addr_add(UNUSED void** state) {
    amxd_object_t* client = NULL;

    const gmap_dhcp_static_address_t mock_static_addr = {
        .index = 1u,
        .mac_address = mock_silent_client.chaddr,
        .ip_address = "192.168.1.100",
        .enable = true,
    };
    const gmap_dhcp_address_t mock_silent_addr_3 = {
        .index = 3u,
        .ip_address = mock_static_addr.ip_address,
        .is_static = true,
    };

    // GIVEN a dhcp server (from setup function)
    // With a known static address
    s_util_create_static_address(1, mock_silent_client.chaddr, mock_silent_addr_3.ip_address, true);
    expect_on_static_address_added(&mock_static_addr);
    amxut_bus_handle_events();

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is added
    s_util_create_client_addr_opt(1, client->index, mock_silent_addr_3.ip_address, NULL, "Another value");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_3);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_after_unknown_opt_add(UNUSED void** state) {
    amxd_object_t* client = NULL;
    static const gmap_dhcp_option_t mock_silent_option_2_mod = {
        .index = 2,
        .tag = 12u,
        .value = "Value 12",
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is modified
    s_util_modify_client_option(1, client->index, 2, 12u, "Value 12");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2_mod);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_after_unknown_opt_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;
    static const gmap_dhcp_option_t mock_silent_option_3 = {
        .index = 3,
        .tag = 12u,
        .value = "Value 12",
    };

    // GIVEN a dhcp server (from setup function)

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is modified
    s_util_create_client_option(1, client->index, 12u, "Value 12");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_3);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();
}

static void s_create_silent_static_addr(void) {
    amxc_var_t params;
    amxd_object_t* templ;

    amxd_object_t* obj = NULL;

    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    templ = amxd_dm_findf(amxut_bus_dm(), "DHCPv4Server.Pool.1.StaticAddress.");
    assert_non_null(templ);

    amxc_var_add_key(bool, &params, "Enable", false);
    amxc_var_add_key(cstring_t, &params, "Chaddr", "42:82:34:81:59:0a");
    amxc_var_add_key(cstring_t, &params, "Yiaddr", "192.168.1.100");
    assert_success(amxd_object_add_instance(&obj, templ, NULL, 0, &params));
    assert_non_null(obj);

    amxc_var_clean(&params);
}

void test_gmap_eth_dev_dhcp_server__fetch_static_addr_after_unknown_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;

    const gmap_dhcp_static_address_t mock_static_addr = {
        .index = 1u,
        .mac_address = mock_silent_client.chaddr,
        .ip_address = "192.168.1.100",
        .enable = true,
    };
    const gmap_dhcp_address_t mock_silent_addr_3a = {
        .index = 3u,
        .ip_address = mock_static_addr.ip_address,
        .is_static = false,
    };
    const gmap_dhcp_address_t mock_silent_addr_3b = {
        .index = 3u,
        .ip_address = mock_static_addr.ip_address,
        .is_static = true,
    };

    // GIVEN a dhcp server (from setup function)
    // With a known static address
    amxut_bus_handle_events();

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is added
    s_util_create_client_addr_opt(1, client->index, mock_silent_addr_3a.ip_address, NULL, "Another value");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_3a);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();

    // WHEN a static address is silently added
    s_create_silent_static_addr();
    // THEN nothing is reported
    amxut_bus_handle_events();

    // WHEN the static address is modified
    s_util_modify_static_address(1, 1, NULL, NULL, true);

    // EXPECT the address to be picked up
    expect_on_static_address_added(&mock_static_addr);
    expect_on_client_address_changed(&mock_silent_client, &mock_silent_addr_3b);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_addr_after_unknown_addr_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;

    const gmap_dhcp_address_t mock_silent_addr_3 = {
        .index = 3u,
        .ip_address = "192.168.1.100",
        .is_static = false,
    };

    // GIVEN a dhcp server (from setup function)
    // With a known static address
    amxut_bus_handle_events();

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is modified
    s_util_modifiy_client_addr_opt(1, client->index, 1, NULL, -1, -1, "Another value");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();

    // WHEN another address is silently added
    s_create_silent_lease(client, "192.168.1.100");
    // THEN nothing is reported
    amxut_bus_handle_events();

    // WHEN the new address is modified
    s_util_modifiy_client_addr_opt(1, client->index, 3, NULL, -1, -1, "Another value");

    // EXPECT the address to be picked up
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_3);
    amxut_bus_handle_events();
}

void test_gmap_eth_dev_dhcp_server__fetch_client_opt_after_unknown_opt_mod(UNUSED void** state) {
    amxd_object_t* client = NULL;

    const gmap_dhcp_option_t mock_silent_opt_3 = {
        .index = 3u,
        .tag = 42,
        .value = "A new Value",
    };

    // GIVEN a dhcp server (from setup function)
    // With a known static address
    amxut_bus_handle_events();

    // WHEN data is added without emitting events
    // THEN nothing is reported
    client = s_create_silent_client();
    amxut_bus_handle_events();

    // WHEN the client address is modified
    s_util_modifiy_client_addr_opt(1, client->index, 1, NULL, -1, -1, "Another value");

    // EXPECT the correct callback is executed
    expect_on_client_added(&mock_silent_client);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_1);
    expect_on_client_option_added(&mock_silent_client, &mock_silent_option_2);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_1);
    expect_on_client_address_added(&mock_silent_client, &mock_silent_addr_2);
    amxut_bus_handle_events();

    // WHEN another address is silently added
    s_create_silent_option(client, 42, "The old Value");
    // THEN nothing is reported
    amxut_bus_handle_events();

    // WHEN the new address is modified
    s_util_modify_client_option(1, client->index, 3, -1, "A new Value");

    // EXPECT the option to be picked up
    expect_on_client_option_added(&mock_silent_client, &mock_silent_opt_3);
    amxut_bus_handle_events();
}
