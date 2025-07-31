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

/**
 * @file Please read documentation in `gmap_eth_dev_dhcp_server.h`.
 */

#include "gmap_eth_dev_dhcp_server.h"
#include "gmap_eth_dev_dhcp.h"
#include "gmap_eth_dev.h"
#include "gmap_eth_dev_includes.h"
#include "gmap_eth_dev_util.h"

#include <amxb/amxb_subscribe.h>
#include <amxd/amxd_object_event.h>
#include <amxb/amxb.h>
#include <amxd/amxd_path.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <string.h>
#include <stdlib.h>

#define GMAP_DHCPV4_CLIENT_SUBPATH "Client."
#define GMAP_DHCPV4_ADDRESS_SUBPATH "IPv4Address."
#define GMAP_DHCPV4_OPTION_SUBPATH "Option."
#define GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH "StaticAddress."

/*
 * Internal structure definitions and helpers.
 */

struct gmap_dhcp_server {
    amxb_bus_ctx_t* ctx;                            // Bus context of the cached DHCP server data model
    amxc_htable_t pools;                            // path -> s_server_pool_t.hit

    gmap_dhcp_server_cbs_t cbs;                     // event callbacks
    void* priv;                                     // private event callback user data.
};

typedef struct s_server_pool {
    amxc_htable_it_t hit;                           // from gmap_eth_dev_dhcp_server_t.pools
    gmap_eth_dev_dhcp_server_t* server;             // Back pointer to the server instance, not owned.

    char* path;                                     // Indexed path to the pool instance, owned.

    amxc_llist_t clients;                           // -> s_dhcp_client_t.it, owning
    amxc_htable_t client_addresses;                 // ip_address -> s_dhcp_address_t.hit, non-owning
    amxc_htable_t static_addresses;                 // ip_address -> s_dhcp_static_address_t.hit, owning

    amxb_subscription_t* subscription_client;
    amxb_subscription_t* subscription_static;
} s_server_pool_t;

typedef struct s_dhcp_client {
    gmap_dhcp_client_t data;

    amxc_llist_it_t it;                             // from s_server_pool_t.clients, owned
    amxc_llist_t addresses;                         // -> s_dhcp_address_t.it, owning
    amxc_llist_t options;                           // -> s_dhcp_option_t.it, owning
} s_dhcp_client_t;

typedef struct s_dhcp_static_address {
    gmap_dhcp_static_address_t data;

    amxc_htable_it_t hit;                           // from s_server_pool_t.static_addresses
} s_dhcp_static_address_t;

typedef struct s_dhcp_address {
    gmap_dhcp_address_t data;

    amxc_llist_it_t it;                             // from s_dhcp_client_t.addresses, owned
    amxc_htable_it_t hit;                           // from s_server_pool_t.client_addresses, non-owned
} s_dhcp_address_t;

typedef struct s_dhcp_option {
    gmap_dhcp_option_t data;

    amxc_llist_it_t it;                             // from s_dhcp_client_t.options, owned
} s_dhcp_option_t;


static inline s_server_pool_t* s_pool_for_client(s_dhcp_client_t* client) {
    return (client == NULL || client->it.llist == NULL) ? NULL
                                                        : amxc_container_of(client->it.llist, s_server_pool_t, clients);
}

static inline s_dhcp_client_t* s_client_from_address(s_dhcp_address_t* addr) {
    return (addr == NULL || addr->it.llist == NULL) ? NULL
                                                    : amxc_container_of(addr->it.llist, s_dhcp_client_t, addresses);
}

#define s_invoke_cb(name, server, ...) do {                                     \
        gmap_eth_dev_dhcp_server_t* server_inst = (server);                     \
        if(server_inst->cbs.name != NULL) {                                     \
            server_inst->cbs.name(server_inst, __VA_ARGS__, server_inst->priv); \
        }                                                                       \
} while(0)


/*
 * Predeclared functions
 */

static inline void s_server_pool_it_clean(const char* key,
                                          amxc_htable_it_t* it);
static inline void s_client_it_clean(amxc_llist_it_t* it);
static inline void s_static_address_it_clean(const char* key,
                                             amxc_htable_it_t* it);
static inline void s_address_it_clean(amxc_llist_it_t* it);
static inline void s_option_it_clean(amxc_llist_it_t* it);

static int s_pool_init_model(s_server_pool_t* pool,
                             const char* path,
                             amxb_bus_ctx_t* ctx);


/*
 * Structure Constructors/destructors/lifecycle utilities
 */

static void s_option_free(s_dhcp_option_t** dhcp_option) {
    when_null(dhcp_option, exit);
    when_null(*dhcp_option, exit);

    amxc_llist_it_take(&(*dhcp_option)->it);
    free((char*) (*dhcp_option)->data.value);
    free(*dhcp_option);
    *dhcp_option = NULL;

exit:
    return;
}

/** Creates a new option instance and adds it to the client. */
static s_dhcp_option_t* s_option_new(s_dhcp_client_t* client,
                                     uint32_t index,
                                     uint32_t tag,
                                     const char* value) {
    s_dhcp_option_t* dhcp_option = malloc(sizeof(s_dhcp_option_t));
    when_null_trace(dhcp_option, exit, ERROR, "Out of memory");

    amxc_llist_it_init(&dhcp_option->it);
    dhcp_option->data = (gmap_dhcp_option_t) {
        .index = index,
        .tag = tag,
        .value = strdup(value),
    };

    when_null_trace(dhcp_option->data.value, error, ERROR, "Out of memory");

    amxc_llist_append(&client->options, &dhcp_option->it);

    goto exit;

error:
    s_option_free(&dhcp_option);

exit:
    return dhcp_option;
}

/* implements amxc_llist_it_delete_t */
static inline void s_option_it_clean(amxc_llist_it_t* it) {
    s_dhcp_option_t* dhcp_option = amxc_llist_it_get_data(it, s_dhcp_option_t, it);
    s_option_free(&dhcp_option);
}



static void s_address_free(s_dhcp_address_t** address) {
    when_null(address, exit);
    when_null(*address, exit);

    amxc_llist_it_take(&(*address)->it);
    amxc_htable_it_clean(&(*address)->hit, NULL);
    free((char*) (*address)->data.ip_address);
    free(*address);
    *address = NULL;

exit:
    return;
}

/** Creates a new address instance and adds it to the client. */
static s_dhcp_address_t* s_address_new(s_dhcp_client_t* client,
                                       uint32_t index,
                                       const char* ip_address,
                                       bool is_static) {
    s_server_pool_t* pool = s_pool_for_client(client);
    s_dhcp_address_t* address = NULL;

    when_null_trace(pool, exit, ERROR, "BUG: client without a pool");

    address = malloc(sizeof(s_dhcp_address_t));
    when_null_trace(address, exit, ERROR, "Out of memory");

    amxc_llist_it_init(&address->it);
    amxc_htable_it_init(&address->hit);
    address->data = (gmap_dhcp_address_t) {
        .index = index,
        .ip_address = strdup(ip_address),
        .is_static = is_static,
    };

    when_null_trace(address->data.ip_address, error, ERROR, "Out of memory");

    amxc_llist_append(&client->addresses, &address->it);
    when_failed_trace(amxc_htable_insert(&pool->client_addresses, ip_address, &address->hit),
                      error, ERROR, "Htable insertion failed. Out of memory?");

    goto exit;

error:
    s_address_free(&address);

exit:
    return address;
}

/* implements amxc_llist_it_delete_t */
static inline void s_address_it_clean(amxc_llist_it_t* it) {
    s_dhcp_address_t* address = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
    s_address_free(&address);
}



static void s_client_free(s_dhcp_client_t** client) {
    when_null(client, exit);
    when_null(*client, exit);

    amxc_llist_it_take(&(*client)->it);
    amxc_llist_clean(&(*client)->addresses, s_address_it_clean);
    amxc_llist_clean(&(*client)->options, s_option_it_clean);
    free((char*) (*client)->data.path);
    free((char*) (*client)->data.tr181_path);
    free((char*) (*client)->data.chaddr);
    free(*client);
    *client = NULL;

exit:
    return;
}

static char* s_client_path_to_tr181(const char* path) {
    amxc_string_t target;
    char* result = NULL;
    size_t path_len;

    amxc_string_init(&target, 0);

    when_str_empty_trace(path, exit, ERROR, "NULL/empty");
    path_len = strlen(path);
    when_true_trace(path_len <= strlen(GMAP_DHCPV4SERVER_PATH "Pool.") ||
                    strncmp(path, GMAP_DHCPV4SERVER_PATH, strlen(GMAP_DHCPV4SERVER_PATH)) != 0,
                    exit, ERROR,
                    "Expected DHCP client path '%s' to start with '" GMAP_DHCPV4SERVER_PATH "'",
                    path);

    amxc_string_grow(&target, strlen("Device.DHCPv4.Server.") + path_len - strlen(GMAP_DHCPV4SERVER_PATH));
    amxc_string_set(&target, "Device.DHCPv4.Server.");
    amxc_string_append(&target,
                       path + strlen(GMAP_DHCPV4SERVER_PATH),
                       path_len - strlen(GMAP_DHCPV4SERVER_PATH));

    result = amxc_string_take_buffer(&target);

exit:
    amxc_string_clean(&target);
    return result;
}

/** Creates a new client instance and adds it to the pool. */
static s_dhcp_client_t* s_client_new(s_server_pool_t* pool,
                                     uint32_t index,
                                     const char* path,
                                     const char* chaddr,
                                     bool active) {
    s_dhcp_client_t* client = malloc(sizeof(s_dhcp_client_t));
    when_null_trace(client, exit, ERROR, "Out of memory");

    amxc_llist_it_init(&client->it);
    amxc_llist_init(&client->addresses);
    amxc_llist_init(&client->options);
    client->data = (gmap_dhcp_client_t) {
        .index = index,
        .path = strdup(path),
        .tr181_path = s_client_path_to_tr181(path),
        .chaddr = strdup(chaddr),
        .active = active,
    };

    when_true_trace(client->data.path == NULL ||
                    client->data.tr181_path == NULL ||
                    client->data.chaddr == NULL,
                    error, ERROR, "Out of memory");

    amxc_llist_prepend(&pool->clients, &client->it);

    goto exit;

error:
    s_client_free(&client);

exit:
    return client;
}

/** implements amxc_llist_it_delete_t */
static inline void s_client_it_clean(amxc_llist_it_t* it) {
    s_dhcp_client_t* client = amxc_llist_it_get_data(it, s_dhcp_client_t, it);
    s_client_free(&client);
}



static void s_static_address_free(s_dhcp_static_address_t** static_address) {
    when_null(static_address, exit);
    when_null(*static_address, exit);

    amxc_htable_it_clean(&(*static_address)->hit, NULL);
    free((char*) (*static_address)->data.ip_address);
    free((char*) (*static_address)->data.mac_address);
    free(*static_address);
    *static_address = NULL;

exit:
    return;
}

/** Creates a new static address instance and adds it to the pool. */
static s_dhcp_static_address_t* s_static_address_new(s_server_pool_t* pool,
                                                     uint32_t index,
                                                     const char* ip_address,
                                                     const char* mac_address,
                                                     bool enable) {
    s_dhcp_static_address_t* static_address = malloc(sizeof(s_dhcp_static_address_t));
    when_null_trace(static_address, exit, ERROR, "Out of memory");

    amxc_htable_it_init(&static_address->hit);
    static_address->data = (gmap_dhcp_static_address_t) {
        .index = index,
        .ip_address = strdup(ip_address),
        .mac_address = strdup(mac_address),
        .enable = enable,
    };

    when_null_trace(static_address->data.ip_address, error, ERROR, "Out of memory");
    when_null_trace(static_address->data.mac_address, error, ERROR, "Out of memory");

    when_failed_trace(amxc_htable_insert(&pool->static_addresses, ip_address, &static_address->hit),
                      error, ERROR, "Htable insertion failed. Out of memory?");

    goto exit;

error:
    s_static_address_free(&static_address);

exit:
    return static_address;
}

/** implements amxc_htable_it_delete_t */
static inline void s_static_address_it_clean(UNUSED const char* key,
                                             amxc_htable_it_t* it) {
    s_dhcp_static_address_t* static_address = amxc_htable_it_get_data(it, s_dhcp_static_address_t, hit);
    s_static_address_free(&static_address);
}



static void s_server_pool_free(s_server_pool_t** server_pool) {
    when_null(server_pool, exit);
    when_null(*server_pool, exit);

    amxc_htable_it_clean(&(*server_pool)->hit, NULL);

    amxb_subscription_delete(&(*server_pool)->subscription_client);
    amxb_subscription_delete(&(*server_pool)->subscription_static);

    amxc_llist_clean(&(*server_pool)->clients, s_client_it_clean);
    /* non-owning, should have been cleaned by cleaning the client list */
    amxc_htable_clean(&(*server_pool)->client_addresses, NULL);
    amxc_htable_clean(&(*server_pool)->static_addresses, s_static_address_it_clean);
    free((*server_pool)->path);
    free(*server_pool);
    *server_pool = NULL;

exit:
    return;
}

/** Creates a new server pool instance and adds it to the server. */
static s_server_pool_t* s_server_pool_new(gmap_eth_dev_dhcp_server_t* server,
                                          const char* path) {
    s_server_pool_t* server_pool = malloc(sizeof(s_server_pool_t));
    when_null_trace(server_pool, exit, ERROR, "Out of memory");

    amxc_htable_it_init(&server_pool->hit);

    server_pool->server = server;
    server_pool->subscription_client = NULL;
    server_pool->subscription_static = NULL;

    amxc_llist_init(&server_pool->clients);
    amxc_htable_init(&server_pool->client_addresses, 0);
    amxc_htable_init(&server_pool->static_addresses, 0);

    server_pool->path = strdup(path);
    when_null_trace(server_pool->path, error, ERROR, "Out of memory");

    when_failed_trace(amxc_htable_insert(&server->pools, path, &server_pool->hit),
                      error, ERROR, "Htable insertion failed. Out of memory?");
    when_failed(s_pool_init_model(server_pool, path, server->ctx), exit);

    goto exit;

error:
    s_server_pool_free(&server_pool);

exit:
    return server_pool;
}

/** implements amxc_htable_it_delete_t */
static inline void s_server_pool_it_clean(UNUSED const char* key,
                                          amxc_htable_it_t* it) {
    s_server_pool_t* server_pool = amxc_htable_it_get_data(it, s_server_pool_t, hit);
    s_server_pool_free(&server_pool);
}



static void s_server_free(gmap_eth_dev_dhcp_server_t** server) {
    when_null(server, exit);
    when_null(*server, exit);

    amxc_htable_clean(&(*server)->pools, s_server_pool_it_clean);
    free(*server);
    *server = NULL;

exit:
    return;
}

/** Creates a new option instance and adds it to the client. */
static gmap_eth_dev_dhcp_server_t* s_server_new(amxb_bus_ctx_t* ctx,
                                                const gmap_dhcp_server_cbs_t* cbs,
                                                void* priv) {
    gmap_eth_dev_dhcp_server_t* server = malloc(sizeof(gmap_eth_dev_dhcp_server_t));
    when_null_trace(server, exit, ERROR, "Out of memory");

    server->ctx = ctx;
    server->cbs = *cbs;
    server->priv = priv;

    when_failed_trace(amxc_htable_init(&server->pools, 4), error, ERROR, "Out of memory");

    goto exit;

error:
    s_server_free(&server);

exit:
    return server;
}



/*
 * Data accessors
 */

static s_dhcp_option_t* s_client_find_option(s_dhcp_client_t* client,
                                             uint32_t index) {
    s_dhcp_option_t* option = NULL;

    amxc_llist_for_each(it, &client->options) {
        s_dhcp_option_t* entry = amxc_llist_it_get_data(it, s_dhcp_option_t, it);
        if(entry->data.index == index) {
            option = entry;
            break;
        }
    }

    return option;
}

static s_dhcp_address_t* s_client_find_address(s_dhcp_client_t* client,
                                               uint32_t index) {
    s_dhcp_address_t* address = NULL;

    amxc_llist_for_each(it, &client->addresses) {
        s_dhcp_address_t* entry = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
        if(entry->data.index == index) {
            address = entry;
            break;
        }
    }

    return address;
}

static s_dhcp_static_address_t* s_pool_find_static_address(s_server_pool_t* pool,
                                                           uint32_t index) {
    s_dhcp_static_address_t* address = NULL;

    amxc_htable_for_each(it, &pool->static_addresses) {
        s_dhcp_static_address_t* entry = amxc_htable_it_get_data(it, s_dhcp_static_address_t, hit);
        if(entry->data.index == index) {
            address = entry;
            break;
        }
    }

    return address;
}

static s_dhcp_static_address_t* s_pool_find_active_static_address(s_server_pool_t* pool,
                                                                  const char* mac_addr,
                                                                  const char* ip_addr) {
    s_dhcp_static_address_t* address = NULL;

    for(amxc_htable_it_t* it = amxc_htable_get(&pool->static_addresses, ip_addr);
        it != NULL;
        it = amxc_htable_it_get_next_key(it)) {

        s_dhcp_static_address_t* entry = amxc_htable_it_get_data(it, s_dhcp_static_address_t, hit);
        if(entry->data.enable && (0 == strcasecmp(entry->data.mac_address, mac_addr))) {
            address = entry;
            break;
        }
    }

    return address;
}

static s_dhcp_client_t* s_pool_find_client(s_server_pool_t* pool,
                                           uint32_t index) {
    s_dhcp_client_t* client = NULL;

    amxc_llist_for_each(it, &pool->clients) {
        s_dhcp_client_t* entry = amxc_llist_it_get_data(it, s_dhcp_client_t, it);
        if(entry->data.index == index) {
            client = entry;
            break;
        }
    }

    return client;
}



/*
 * Event subscriptions and data reading
 */

typedef struct s_path_indices {
    bool is_client;
    uint32_t client;
    bool is_address;
    uint32_t address;
    bool is_option;
    uint32_t option;
    bool is_static_address;
    uint32_t static_address;
} s_path_indices_t;

static inline const char* s_find_segment_end(const char* path) {
    const char* end = strchr(path, '.');

    if(end == NULL) {
        end = strchr(path, '\0');
    }

    return end;
}

/** Splits and fetches the path indices given a subpath within the DHCP server pool. */
static int s_split_subpath(s_path_indices_t* out,
                           const char* path) {
    int result = -1;
    const char* end;

    *out = (s_path_indices_t) { 0 };

    if(0 == strncmp(path, GMAP_DHCPV4_CLIENT_SUBPATH, strlen(GMAP_DHCPV4_CLIENT_SUBPATH))) {
        /* path = Client.<id>.[(Address|Option).<id>]. */
        out->is_client = true;
        path += strlen(GMAP_DHCPV4_CLIENT_SUBPATH);
        when_str_empty_status(path, exit, result = 0);
        end = s_find_segment_end(path);
        out->client = gmap_eth_dev_util_parse_index(path, end);
        when_true_trace(out->client == 0, exit, ERROR,
                        "Failed to parse client index from '%.*s'",
                        (int) (end - path), path);

        path = (*end == '\0') ? end : end + 1;
        if(0 == strncmp(path, GMAP_DHCPV4_ADDRESS_SUBPATH, strlen(GMAP_DHCPV4_ADDRESS_SUBPATH))) {
            /* path = Address.<id>. */
            out->is_address = true;
            path += strlen(GMAP_DHCPV4_ADDRESS_SUBPATH);
            when_str_empty_status(path, exit, result = 0);
            end = s_find_segment_end(path);
            out->address = gmap_eth_dev_util_parse_index(path, end);
            when_true_trace(out->address == 0, exit, ERROR,
                            "Failed to parse client address index from '%.*s'",
                            (int) (end - path), path);

            result = 0;
        } else if(0 == strncmp(path, GMAP_DHCPV4_OPTION_SUBPATH, strlen(GMAP_DHCPV4_OPTION_SUBPATH))) {
            /* path = Option.<id>. */
            out->is_option = true;
            path += strlen(GMAP_DHCPV4_OPTION_SUBPATH);
            when_str_empty_status(path, exit, result = 0);
            end = s_find_segment_end(path);
            out->option = gmap_eth_dev_util_parse_index(path, end);
            when_true_trace(out->option == 0, exit, ERROR,
                            "Failed to parse client option index from '%.*s'",
                            (int) (end - path), path);

            result = 0;
        } else if(*path == '\0') {
            result = 0;
        } else {
            SAH_TRACEZ_WARNING(ME, "Failed to parse client subpath '%s'", path);
        }
    } else if(0 == strncmp(path, GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH, strlen(GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH))) {
        /* path = StaticAddress.<id>. */
        out->is_static_address = true;
        path += strlen(GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH);
        when_str_empty_status(path, exit, result = 0);
        end = s_find_segment_end(path);
        out->static_address = gmap_eth_dev_util_parse_index(path, end);
        when_true_trace(out->static_address == 0, exit, ERROR,
                        "Failed to parse static address index from '%.*s'",
                        (int) (end - path), path);

        result = 0;
    } else {
        SAH_TRACEZ_ERROR(ME, "Failed to parse subpath '%s'", path);
    }

exit:
    return result;
}

/** @brief Creates the static address instance for the given data.
 *
 * Creates a new static address entry. On success, the entry is stored in the
 * static address table.
 *
 * If an entry already exists, no new entry is created and an error is reported
 * instead.
 *
 * @param pool The server pool instance that contains the static address.
 * @param index The index of the static address instance within the pool.
 * @param data Variant with parameter data.
 *
 * @return The created static address instance, or NULL on error.
 */
static s_dhcp_static_address_t* s_pool_init_static_address(s_server_pool_t* pool,
                                                           uint32_t index,
                                                           const amxc_var_t* data) {
    s_dhcp_static_address_t* result = NULL;
    const char* mac = GET_CHAR(data, "Chaddr");
    const char* ip = GET_CHAR(data, "Yiaddr");
    bool enabled = GET_BOOL(data, "Enable");

    if(s_pool_find_static_address(pool, index) != NULL) {
        SAH_TRACEZ_ERROR(ME, "Duplicate static address with index %" PRIu32, index);
    } else {
        result = s_static_address_new(pool, index, ip, mac, enabled);
    }
    return result;
}

static void s_pool_attach_static_address(s_server_pool_t* pool,
                                         s_dhcp_static_address_t* address,
                                         bool attach) {
    when_true(address->data.enable != attach, exit);
    /* If there exists already a different enabled static address with this
     * address/mac combination, then ignore the detach. */
    if(!attach) {
        for(amxc_htable_it_t* it = amxc_htable_get(&pool->static_addresses, address->data.ip_address);
            it != NULL;
            it = amxc_htable_it_get_next_key(it)) {
            s_dhcp_static_address_t* addr = amxc_htable_it_get_data(it, s_dhcp_static_address_t, hit);
            if((addr == address) || !addr->data.enable || (0 != strcasecmp(addr->data.mac_address, address->data.mac_address))) {
                continue;
            }
            goto exit;
        }
    }

    for(amxc_htable_it_t* it = amxc_htable_get(&pool->client_addresses, address->data.ip_address);
        it != NULL;
        it = amxc_htable_it_get_next_key(it)) {
        s_dhcp_address_t* addr = amxc_htable_it_get_data(it, s_dhcp_address_t, hit);
        s_dhcp_client_t* client = s_client_from_address(addr);
        if(client == NULL) {
            SAH_TRACEZ_ERROR(ME, "BUG: loose client address in pool");
            continue;
        }
        if((addr->data.is_static != attach) && (0 == strcasecmp(client->data.chaddr, address->data.mac_address))) {
            addr->data.is_static = attach;

            s_invoke_cb(on_client_address_changed, pool->server, &client->data, &addr->data);
        }
    }

exit:
    return;
}

static void s_pool_modify_static_address(s_server_pool_t* pool,
                                         s_dhcp_static_address_t* address,
                                         const amxc_var_t* parameters) {
    const amxc_var_t* var_mac = GET_ARG(parameters, "Chaddr");
    const char* mac = var_mac == NULL ? address->data.mac_address : GET_CHAR(var_mac, "to");
    bool changed_mac = var_mac != NULL && strcasecmp(mac, address->data.mac_address) != 0;
    const amxc_var_t* var_ip = GET_ARG(parameters, "Yiaddr");
    const char* ip = var_ip == NULL ? address->data.ip_address : GET_CHAR(var_ip, "to");
    bool changed_ip = var_ip != NULL && strcmp(ip, address->data.ip_address) != 0;
    const amxc_var_t* var_enabled = GET_ARG(parameters, "Enable");
    bool enabled = var_enabled == NULL ? address->data.enable : GET_BOOL(var_enabled, "to");

    if(changed_mac || changed_ip) {
        if(address->data.enable) {
            address->data.enable = false;
            s_pool_attach_static_address(pool, address, false);
            address->data.enable = true;
        }
        s_invoke_cb(on_static_address_removed, pool->server, &address->data);

        if(changed_ip) {
            amxc_htable_it_take(&address->hit);
            free((char*) address->data.ip_address);
            address->data.ip_address = strdup(ip);
            when_null_trace(address->data.ip_address, error, ERROR, "Out of memory");
            when_failed_trace(amxc_htable_insert(&pool->static_addresses, ip, &address->hit),
                              error, ERROR, "Failed to insert static address");
        }
        if(changed_mac) {
            free((char*) address->data.mac_address);
            address->data.mac_address = strdup(mac);
            when_null_trace(address->data.mac_address, error, ERROR, "Out of memory");
        }
        address->data.enable = enabled;

        s_invoke_cb(on_static_address_added, pool->server, &address->data);
        s_pool_attach_static_address(pool, address, true);
    } else if(enabled != address->data.enable) {
        address->data.enable = enabled;

        s_invoke_cb(on_static_address_changed, pool->server, &address->data);
        s_pool_attach_static_address(pool, address, enabled);
    }

    return;

error:
    s_static_address_free(&address);
}

static void s_pool_init_static_addresses(s_server_pool_t* pool,
                                         const amxc_var_t* data) {
    const char* pool_path = pool->path;
    size_t pool_path_size = strlen(pool_path);

    amxc_var_for_each(entry, data) {
        const char* path = amxc_var_key(entry);
        s_path_indices_t indices;

        if(0 != strncmp(path, pool_path, pool_path_size)) {
            continue;
        }
        path += pool_path_size;
        if(0 != s_split_subpath(&indices, path)) {
            continue;
        }
        if(indices.static_address == 0) {
            continue;
        }
        s_pool_init_static_address(pool, indices.static_address, entry);
    }
}

static void s_pool_fetch_static_address(s_server_pool_t* pool,
                                        uint32_t index) {
    int status = -1;
    amxc_string_t path;
    amxc_var_t result;
    s_dhcp_static_address_t* address = NULL;

    amxc_var_init(&result);
    amxc_string_init(&path, 0);

    when_failed_trace(amxc_string_setf(&path, "%s" GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH "%" PRIu32 ".",
                                       pool->path, index),
                      exit, ERROR, "Out of memory");
    status = amxb_get(pool->server->ctx, amxc_string_get(&path, 0), 1, &result, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
    when_failed_trace(status, exit,
                      ERROR, "amxb_get('%s') failed (%d)",
                      amxc_string_get(&path, 0), status);
    s_pool_init_static_addresses(pool, amxc_var_get_first(&result));

    address = s_pool_find_static_address(pool, index);
    /* The address wasn't found after all */
    when_null(address, exit);

    s_invoke_cb(on_static_address_added, pool->server, &address->data);
    s_pool_attach_static_address(pool, address, true);

exit:
    amxc_var_clean(&result);
    amxc_string_clean(&path);
}

static void s_pool_on_static_cb(UNUSED const char* const sig_name,
                                const amxc_var_t* const notification_data,
                                void* const priv) {
    s_server_pool_t* const pool = priv;
    s_dhcp_static_address_t* addr;
    const size_t pool_path_size = strlen(pool->path);
    const char* const notification = GET_CHAR(notification_data, "notification");
    const char* const path = GET_CHAR(notification_data, "path");
    const char* subpath;
    s_path_indices_t indices;
    uint32_t index;

    when_str_empty_trace(path, exit, ERROR, "NULL or empty string");
    when_str_empty_trace(notification, exit, ERROR, "NULL or empty string");
    when_true_trace(0 != strncmp(path, pool->path, pool_path_size), exit, ERROR, "Received notification for different pool");
    subpath = path + pool_path_size;

    if(0 == strcmp(notification, "dm:object-changed")) {
        when_failed_trace(s_split_subpath(&indices, subpath), exit, ERROR, "Invalid static address path");
        index = indices.static_address;
        addr = s_pool_find_static_address(pool, index);
        if(addr == NULL) {
            SAH_TRACEZ_WARNING(ME, "Instance changed of unknown static address '%s'", path);
            s_pool_fetch_static_address(pool, index);
        } else {
            s_pool_modify_static_address(pool, addr, GET_ARG(notification_data, "parameters"));
        }
    } else if(0 == strcmp(subpath, GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH)) {
        index = GET_UINT32(notification_data, "index");
        if(0 == strcmp(notification, "dm:instance-removed")) {
            addr = s_pool_find_static_address(pool, index);
            when_null_trace(addr, exit, ERROR, "Instance removed of unknown static address '%s'", path);
            if(addr->data.enable) {
                addr->data.enable = false;
                s_pool_attach_static_address(pool, addr, false);
                addr->data.enable = true;
            }
            s_invoke_cb(on_static_address_removed, pool->server, &addr->data);

            s_static_address_free(&addr);
        } else {
            addr = s_pool_init_static_address(pool, index, GET_ARG(notification_data, "parameters"));
            when_null_trace(addr, exit, ERROR, "Failed to create new static address instance '%s'", path);

            s_invoke_cb(on_static_address_added, pool->server, &addr->data);
            s_pool_attach_static_address(pool, addr, true);
        }
    } /* Else: some other sub-path within the static addresses that we're not interested in. */

exit:
    return;
}

static s_dhcp_client_t* s_pool_init_client(s_server_pool_t* pool,
                                           uint32_t index,
                                           const char* path,
                                           const amxc_var_t* data) {
    s_dhcp_client_t* client = NULL;
    const char* chaddr = GET_CHAR(data, "Chaddr");
    bool active = GET_BOOL(data, "Active");

    when_not_null_trace(s_pool_find_client(pool, index), exit, ERROR, "Duplicate client '%s'", amxc_var_key(data));
    when_str_empty_trace(chaddr, exit, ERROR, "Found client without chaddr");

    client = s_client_new(pool, index, path, chaddr, active);

exit:
    return client;
}

static void s_pool_modify_client(s_server_pool_t* pool,
                                 s_dhcp_client_t* client,
                                 const amxc_var_t* parameters) {
    const amxc_var_t* var_mac = GET_ARG(parameters, "Chaddr");
    const char* mac = var_mac == NULL ? client->data.chaddr : GET_CHAR(var_mac, "to");
    bool changed_mac = var_mac != NULL && strcasecmp(mac, client->data.chaddr) != 0;
    const amxc_var_t* var_active = GET_ARG(parameters, "Active");
    bool active = var_active == NULL ? client->data.active : GET_BOOL(var_active, "to");
    bool changed_active = var_active != NULL && active != client->data.active;

    if(changed_mac) {
        s_invoke_cb(on_client_removed, pool->server, &client->data);

        free((char*) client->data.chaddr);
        client->data.chaddr = strdup(mac);
        when_null_trace(client->data.chaddr, error, ERROR, "Out of memory");
        amxc_llist_for_each(it, &client->addresses) {
            s_dhcp_address_t* address = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
            address->data.is_static = s_pool_find_active_static_address(pool, mac, address->data.ip_address);
        }

        s_invoke_cb(on_client_added, pool->server, &client->data);
        amxc_llist_for_each(it, &client->options) {
            s_dhcp_option_t* option = amxc_llist_it_get_data(it, s_dhcp_option_t, it);
            s_invoke_cb(on_client_option_added, pool->server, &client->data, &option->data);
        }
        amxc_llist_for_each(it, &client->addresses) {
            s_dhcp_address_t* address = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
            s_invoke_cb(on_client_address_added, pool->server, &client->data, &address->data, false);
        }
    } else if(changed_active) {
        client->data.active = active;

        s_invoke_cb(on_client_changed, pool->server, &client->data);
    }

    return;

error:
    s_client_free(&client);

}

static s_dhcp_option_t* s_pool_init_option(s_dhcp_client_t* client,
                                           uint32_t index,
                                           const amxc_var_t* data) {
    s_dhcp_option_t* option = NULL;
    uint32_t tag = GET_UINT32(data, "Tag");
    const char* value = GET_CHAR(data, "Value");

    when_not_null_trace(s_client_find_option(client, index), exit, ERROR, "Duplicate option '%s'", amxc_var_key(data));

    option = s_option_new(client, index, tag, value);

exit:
    return option;
}

static void s_pool_modify_option(s_server_pool_t* pool,
                                 s_dhcp_client_t* client,
                                 s_dhcp_option_t* option,
                                 const amxc_var_t* parameters) {
    const amxc_var_t* var_tag = GET_ARG(parameters, "Tag");
    uint32_t tag = var_tag == NULL ? option->data.tag : GET_UINT32(var_tag, "to");
    bool changed_tag = var_tag != NULL && tag != option->data.tag;
    const amxc_var_t* var_value = GET_ARG(parameters, "Value");
    const char* value = var_value == NULL ? option->data.value : GET_CHAR(var_value, "to");
    bool changed_value = var_value != NULL && strcmp(value, option->data.value) != 0;

    if(changed_tag) {
        s_invoke_cb(on_client_option_removed, pool->server, &client->data, &option->data);

        option->data.tag = tag;
        if(changed_value) {
            free((char*) option->data.value);
            option->data.value = strdup(value);
            when_null_trace(option->data.value, error, ERROR, "Out of memory");
        }

        s_invoke_cb(on_client_option_added, pool->server, &client->data, &option->data);
    } else if(changed_value) {
        free((char*) option->data.value);
        option->data.value = strdup(value);
        when_null_trace(option->data.value, error, ERROR, "Out of memory");

        s_invoke_cb(on_client_option_changed, pool->server, &client->data, &option->data);
    }

    return;

error:
    s_option_free(&option);
}

static s_dhcp_address_t* s_pool_init_address(s_server_pool_t* pool,
                                             s_dhcp_client_t* client,
                                             uint32_t index,
                                             const amxc_var_t* data) {
    s_dhcp_address_t* address = NULL;
    const char* ip_address = GET_CHAR(data, "IPAddress");
    bool is_static;

    when_not_null_trace(s_client_find_address(client, index), exit, ERROR, "Duplicate address '%s'", amxc_var_key(data));
    when_str_empty_trace(ip_address, exit, ERROR, "Found client address without ipaddress");

    is_static = NULL != s_pool_find_active_static_address(pool, client->data.chaddr, ip_address);

    address = s_address_new(client, index, ip_address, is_static);

exit:
    return address;
}

static void s_pool_modify_address(s_server_pool_t* pool,
                                  s_dhcp_client_t* client,
                                  s_dhcp_address_t* address,
                                  const amxc_var_t* parameters) {
    const amxc_var_t* var_ip = GET_ARG(parameters, "IPAddress");
    const char* ip = var_ip == NULL ? address->data.ip_address : GET_CHAR(var_ip, "to");
    bool changed_ip = var_ip != NULL && strcmp(ip, address->data.ip_address) != 0;

    if(changed_ip) {
        amxc_llist_it_take(&address->it);
        s_invoke_cb(on_client_address_removed, pool->server, &client->data, &address->data, true);
        amxc_llist_append(&client->addresses, &address->it);

        amxc_htable_it_take(&address->hit);
        free((char*) address->data.ip_address);
        address->data.ip_address = strdup(ip);
        when_null_trace(address->data.ip_address, error, ERROR, "Out of memory");
        when_failed_trace(amxc_htable_insert(&pool->client_addresses, ip, &address->hit),
                          error, ERROR, "Failed to insert client address");

        address->data.is_static = s_pool_find_active_static_address(pool, client->data.chaddr, ip);

        s_invoke_cb(on_client_address_added, pool->server, &client->data, &address->data, true);
    }

    return;

error:
    s_address_free(&address);
}

static void s_pool_init_clients(s_server_pool_t* pool,
                                amxc_var_t* data) {
    const char* pool_path = pool->path;
    size_t pool_path_size = strlen(pool_path);

    /* Entries may be added in any random order.
     * Therefore, loop twice to deal with the clients first.
     * Handled and invalid entries are deleted already.
     */
    amxc_var_for_each(entry, data) {
        s_path_indices_t indices;
        const char* path = amxc_var_key(entry);

        if(amxc_htable_is_empty(amxc_var_constcast(amxc_htable_t, entry))) {
            amxc_var_delete(&entry);
            continue;
        }
        if(0 != strncmp(path, pool_path, pool_path_size)) {
            amxc_var_delete(&entry);
            continue;
        }
        path += pool_path_size;
        if(0 != s_split_subpath(&indices, path)) {
            amxc_var_delete(&entry);
            continue;
        }
        if((indices.client == 0) || indices.is_address || indices.is_option) {
            continue;
        }
        s_pool_init_client(pool, indices.client, amxc_var_key(entry), entry);
    }
    amxc_var_for_each(entry, data) {
        /* Items with a bad path were already deleted in the previous loop.
         * So no need to verify again.
         */
        s_path_indices_t indices;
        s_dhcp_client_t* client;
        const char* path = amxc_var_key(entry);

        path += pool_path_size;
        if(0 != s_split_subpath(&indices, path)) {
            SAH_TRACEZ_ERROR(ME, "BUG: Failed to re-parse client entry path.");
            continue;
        }
        client = s_pool_find_client(pool, indices.client);
        if(client == NULL) {
            SAH_TRACEZ_ERROR(ME, "Found client subpath '%s' for unknown client", path);
            continue;
        }

        if(indices.option != 0) {
            s_pool_init_option(client, indices.option, entry);
        } else if(indices.address != 0) {
            s_pool_init_address(pool, client, indices.address, entry);
        }
    }
}

static void s_pool_fetch_client(s_server_pool_t* pool,
                                uint32_t index,
                                uint32_t address,
                                uint32_t option) {
    int status = -1;
    amxc_string_t path;
    amxc_var_t result;
    s_dhcp_client_t* client = NULL;

    amxc_var_init(&result);
    amxc_string_init(&path, 0);

    when_failed_trace(amxc_string_setf(&path, "%s" GMAP_DHCPV4_CLIENT_SUBPATH "%" PRIu32 ".",
                                       pool->path, index),
                      exit, ERROR, "Out of memory");
    if(address != 0) {
        when_failed_trace(amxc_string_appendf(&path, GMAP_DHCPV4_ADDRESS_SUBPATH "%" PRIu32 ".",
                                              address),
                          exit, ERROR, "Out of memory");
    } else if(option != 0) {
        when_failed_trace(amxc_string_appendf(&path, GMAP_DHCPV4_OPTION_SUBPATH "%" PRIu32 ".",
                                              option),
                          exit, ERROR, "Out of memory");
    }
    status = amxb_get(pool->server->ctx, amxc_string_get(&path, 0), 2, &result, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
    when_failed_trace(status, exit,
                      ERROR, "amxb_get('%s') failed (%d)",
                      amxc_string_get(&path, 0), status);
    s_pool_init_clients(pool, amxc_var_get_first(&result));

    client = s_pool_find_client(pool, index);
    /* The client wasn't found after all */
    when_null(client, exit);

    /* s_pool_init_clients does not invoke any callbacks, do that here. */
    if(address != 0) {
        s_dhcp_address_t* addr = s_client_find_address(client, address);
        when_null(addr, exit);
        s_invoke_cb(on_client_address_added, pool->server, &client->data, &addr->data, true);
    } else if(option != 0) {
        s_dhcp_option_t* opt = s_client_find_option(client, option);
        when_null(opt, exit);
        s_invoke_cb(on_client_option_added, pool->server, &client->data, &opt->data);
    } else {
        s_invoke_cb(on_client_added, pool->server, &client->data);
        amxc_llist_for_each(it, &client->options) {
            s_dhcp_option_t* opt = amxc_llist_it_get_data(it, s_dhcp_option_t, it);
            s_invoke_cb(on_client_option_added, pool->server, &client->data, &opt->data);
        }
        amxc_llist_for_each(it, &client->addresses) {
            s_dhcp_address_t* addr = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
            s_invoke_cb(on_client_address_added, pool->server, &client->data, &addr->data, true);
        }
    }

exit:
    amxc_var_clean(&result);
    amxc_string_clean(&path);
}

static void s_pool_on_client_cb(UNUSED const char* const sig_name,
                                const amxc_var_t* const notification_data,
                                void* const priv) {
    s_server_pool_t* pool = priv;
    const size_t pool_path_size = strlen(pool->path);
    const char* const notification = GET_CHAR(notification_data, "notification");
    const char* const path = GET_CHAR(notification_data, "path");
    const char* subpath;
    s_path_indices_t indices = { 0 };
    uint32_t index;

    s_dhcp_client_t* client;
    s_dhcp_address_t* address;
    s_dhcp_option_t* option;

    when_str_empty_trace(path, exit, ERROR, "NULL or empty string");
    when_str_empty_trace(notification, exit, ERROR, "NULL or empty string");
    when_true_trace(0 != strncmp(path, pool->path, pool_path_size), exit, ERROR, "Received notification for different pool");
    subpath = path + pool_path_size;
    when_failed_trace(s_split_subpath(&indices, subpath), exit, ERROR,
                      "Invalid client sub-path '%s'", path);
    if(0 == strcmp(notification, "dm:object-changed")) {
        when_true_trace(indices.client == 0 ||
                        (indices.is_option && indices.option == 0) ||
                        (indices.is_address && indices.address == 0),
                        exit, ERROR, "Received changed event from incomplete client path '%s'", path);
        client = s_pool_find_client(pool, indices.client);
        if(client == NULL) {
            SAH_TRACEZ_WARNING(ME, "(Sub-)instance changed of unknown client '%s', fetching again", path);
            s_pool_fetch_client(pool, indices.client, 0, 0);
        } else if(indices.is_address) {
            address = s_client_find_address(client, indices.address);
            if(address == NULL) {
                SAH_TRACEZ_WARNING(ME, "Instance changed of unknown client address '%s'", path);
                s_pool_fetch_client(pool, indices.client, indices.address, 0);
            } else {
                s_pool_modify_address(pool, client, address, GET_ARG(notification_data, "parameters"));
            }
        } else if(indices.is_option) {
            option = s_client_find_option(client, indices.option);
            if(option == NULL) {
                SAH_TRACEZ_WARNING(ME, "Instance changed of unknown client option '%s'", path);
                s_pool_fetch_client(pool, indices.client, 0, indices.option);
            } else {
                s_pool_modify_option(pool, client, option, GET_ARG(notification_data, "parameters"));
            }
        } else {
            s_pool_modify_client(pool, client, GET_ARG(notification_data, "parameters"));
        }
    } else {
        when_true_trace((indices.is_option && indices.option != 0) ||
                        (indices.is_address && indices.address != 0) ||
                        (!indices.is_option && !indices.is_address && indices.client != 0),
                        exit, ERROR, "Received added/removed event from complete client path '%s'", path);
        index = GET_UINT32(notification_data, "index");
        if(0 == strcmp(notification, "dm:instance-removed")) {
            client = s_pool_find_client(pool, indices.client == 0 ? index : indices.client);
            when_null_trace(client, exit, ERROR, "(Sub-)instance removed of unknown client '%s'", path);
            if(indices.is_address) {
                address = s_client_find_address(client, index);
                when_null_trace(address, exit, ERROR, "Instance removed of unknown client address '%s'", path);

                amxc_llist_it_take(&address->it);
                s_invoke_cb(on_client_address_removed, pool->server, &client->data, &address->data, false);
                s_address_free(&address);
            } else if(indices.is_option) {
                option = s_client_find_option(client, index);
                when_null_trace(option, exit, ERROR, "Instance removed of unknown client option '%s'", path);

                s_invoke_cb(on_client_option_removed, pool->server, &client->data, &option->data);
                s_option_free(&option);
            } else {
                s_invoke_cb(on_client_removed, pool->server, &client->data);
                s_client_free(&client);
            }
        } else {
            if(indices.is_address) {
                client = s_pool_find_client(pool, indices.client);
                if(client == NULL) {
                    SAH_TRACEZ_WARNING(ME, "Found client address '%s' for unknown client, fetching again", path);
                    s_pool_fetch_client(pool, indices.client, 0, 0);
                } else {
                    address = s_pool_init_address(pool, client, index, GET_ARG(notification_data, "parameters"));
                    when_null_trace(address, exit, ERROR, "Failed to create new client address instance '%s'", path);

                    s_invoke_cb(on_client_address_added, pool->server, &client->data, &address->data, true);
                }
            } else if(indices.is_option) {
                client = s_pool_find_client(pool, indices.client);
                if(client == NULL) {
                    SAH_TRACEZ_WARNING(ME, "Found client option '%s' for unknown client, fetching again", path);
                    s_pool_fetch_client(pool, indices.client, 0, 0);
                } else {
                    option = s_pool_init_option(client, index, GET_ARG(notification_data, "parameters"));
                    when_null_trace(option, exit, ERROR, "Failed to create new client option instance '%s'", path);

                    s_invoke_cb(on_client_option_added, pool->server, &client->data, &option->data);
                }
            } else {
                amxc_string_t client_path;
                amxc_string_init(&client_path, 0);
                amxc_string_set(&client_path, path);
                amxc_string_appendf(&client_path, "%" PRIu32 ".", index);
                client = s_pool_init_client(pool, index, amxc_string_get(&client_path, 0),
                                            GET_ARG(notification_data, "parameters"));
                amxc_string_clean(&client_path);
                when_null_trace(client, exit, ERROR,
                                "Failed to create new client instance '%s' with index %" PRIu32,
                                path, index);

                s_invoke_cb(on_client_added, pool->server, &client->data);
            }
        }
    }

exit:
    return;
}

static int s_pool_init_model(s_server_pool_t* pool,
                             const char* path,
                             amxb_bus_ctx_t* ctx) {
    int result = -1;
    size_t charc;
    amxc_string_t pool_expression;
    amxc_var_t ret;

    amxc_string_init(&pool_expression, 0);
    amxc_var_init(&ret);
    charc = amxc_string_set(&pool_expression, path);
    when_true_trace(charc == 0, exit, ERROR,
                    "Failed to build pool expression. Device info from DHCP "
                    "server pool '%s' won't appear in gMap.",
                    path);

    /* subscribe static */
    result = amxc_string_append(&pool_expression,
                                GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH,
                                strlen(GMAP_DHCPV4_STATIC_ADDRESS_SUBPATH));
    when_failed_trace(result, exit, ERROR, "Error building DHCPv4 static addresses expression.");
    result = amxb_subscription_new(&pool->subscription_static, ctx,
                                   amxc_string_get(&pool_expression, 0),
                                   "notification in ['dm:instance-added', 'dm:instance-removed', 'dm:object-changed']",
                                   s_pool_on_static_cb, pool);
    when_failed_trace(result, exit, ERROR,
                      "Failed to subscribe to static addresses for DHCP server pool %s.", path);

    /* get static */
    result = amxc_string_append(&pool_expression, "*.", 2);
    when_failed_trace(result, exit, ERROR, "Error building static DHCP expression.");
    result = amxb_get(ctx, amxc_string_get(&pool_expression, 0), 1, &ret, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
    when_failed_trace(result, exit,
                      ERROR, "amxb_get('%s') failed (%d)",
                      amxc_string_get(&pool_expression, 0), result);
    s_pool_init_static_addresses(pool, amxc_var_get_first(&ret));


    /* subscribe client */
    amxc_string_remove_at(&pool_expression, charc, SIZE_MAX);
    result = amxc_string_append(&pool_expression,
                                GMAP_DHCPV4_CLIENT_SUBPATH,
                                strlen(GMAP_DHCPV4_CLIENT_SUBPATH));
    when_failed_trace(result, exit, ERROR,
                      "Error building DHCPv4 client expression. "
                      "Device info from DHCP won't appear in gMap.");
    result = amxb_subscription_new(&pool->subscription_client, ctx,
                                   amxc_string_get(&pool_expression, 0),
                                   "notification in ['dm:instance-added', 'dm:instance-removed', 'dm:object-changed']",
                                   s_pool_on_client_cb, pool);
    when_failed_trace(result, exit, ERROR, "Error subscibing to DHCPv4. Device info from DHCP won't appear in gMap.");

    /* get client */
    result = amxc_string_append(&pool_expression, "*.", 2);
    when_failed_trace(result, exit, ERROR, "Error building dynamic DHCP expression.");
    result = amxb_get(ctx, amxc_string_get(&pool_expression, 0), 2, &ret, GMAP_ETH_DEV_BUS_TIMEOUT_SEC);
    when_failed_trace(result, exit,
                      ERROR, "amxb_get('%s') failed (%d)",
                      amxc_string_get(&pool_expression, 0), result);
    s_pool_init_clients(pool, amxc_var_get_first(&ret));

    amxc_llist_for_each(cit, &pool->clients) {
        s_dhcp_client_t* client = amxc_llist_it_get_data(cit, s_dhcp_client_t, it);
        s_invoke_cb(on_client_added, pool->server, &client->data);
        amxc_llist_for_each(it, &client->options) {
            s_dhcp_option_t* option = amxc_llist_it_get_data(it, s_dhcp_option_t, it);
            s_invoke_cb(on_client_option_added, pool->server, &client->data, &option->data);
        }
        amxc_llist_for_each(it, &client->addresses) {
            s_dhcp_address_t* address = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
            s_invoke_cb(on_client_address_added, pool->server, &client->data, &address->data, false);
        }
    }
    amxc_htable_for_each(it, &pool->static_addresses) {
        s_dhcp_static_address_t* static_address = amxc_htable_it_get_data(it, s_dhcp_static_address_t, hit);
        s_invoke_cb(on_static_address_added, pool->server, &static_address->data);
    }

exit:
    amxc_string_clean(&pool_expression);
    amxc_var_clean(&ret);
    return result;
}



/*
 * Public API
 */

void gmap_eth_dev_dhcp_server_new(gmap_eth_dev_dhcp_server_t** server,
                                  amxb_bus_ctx_t* ctx,
                                  const gmap_dhcp_server_cbs_t* cbs,
                                  void* priv) {
    when_null_trace(server, exit, ERROR, "NULL");
    *server = NULL;

    when_null_trace(ctx, exit, ERROR, "NULL");
    when_null_trace(cbs, exit, ERROR, "NULL");

    *server = s_server_new(ctx, cbs, priv);

exit:
    return;
}

void gmap_eth_dev_dhcp_server_delete(gmap_eth_dev_dhcp_server_t** server) {
    s_server_free(server);
}

void gmap_eth_dev_dhcp_server_add_pool(gmap_eth_dev_dhcp_server_t* server,
                                       const char* path) {
    when_null_trace(server, exit, ERROR, "NULL");
    when_str_empty_trace(path, exit, ERROR, "NULL or empty string");

    when_not_null(amxc_htable_get(&server->pools, path), exit);

    s_server_pool_new(server, path);

exit:
    return;
}

void gmap_eth_dev_dhcp_server_remove_pool(gmap_eth_dev_dhcp_server_t* server,
                                          const char* path) {
    amxc_htable_it_t* it;
    s_server_pool_t* pool;

    when_null_trace(server, exit, ERROR, "NULL");
    when_str_empty_trace(path, exit, ERROR, "NULL or empty string");

    it = amxc_htable_get(&server->pools, path);
    when_null(it, exit);

    pool = amxc_htable_it_get_data(it, s_server_pool_t, hit);
    s_server_pool_free(&pool);

exit:
    return;
}

int gmap_eth_dev_dhcp_server_client_foreach_address(const gmap_dhcp_client_t* client,
                                                    gmap_eth_dev_dhcp_server_on_client_address cb,
                                                    void* priv) {
    int result = -1;
    s_dhcp_client_t* real_client;

    when_null_trace(client, exit, ERROR, "NULL");
    when_null_trace(cb, exit, ERROR, "NULL");

    real_client = amxc_container_of(client, s_dhcp_client_t, data);
    amxc_llist_for_each(it, &real_client->addresses) {
        s_dhcp_address_t* address = amxc_llist_it_get_data(it, s_dhcp_address_t, it);
        cb(client, &address->data, priv);
    }

    result = 0;

exit:
    return result;
}
