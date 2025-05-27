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

#if !defined(__GMAP_ETH_DEV_DHCP_SERVER_H__)
#define __GMAP_ETH_DEV_DHCP_SERVER_H__

#include <stdbool.h>
#include <stdint.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_types.h>
#include <amxb/amxb.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file
 * DHCPv4Server. data model cache replicates the tr-181 DHCPv4Server. data model
 * for local use.
 *
 * The DHCPv4 server data model is a standardized model. Custom extensions to
 * this model may therefore not be present in all environments where gmap is
 * deployed.
 *
 * The DHCPv4Server data model is not completely replicated here. Only the parts
 * used by gmap_mod_ethernet_dev.
 */

/**
 * @brief Opaque pointer to a dhcp server structure.
 *
 * The dhcp server object manages the subscriptions and data belonging to the
 * external DHCPv4Server data model.
 */
typedef struct gmap_dhcp_server gmap_eth_dev_dhcp_server_t;

/** @brief DHCP client data. */
typedef struct gmap_dhcp_client {
    uint32_t index;
    /** The real DHCPv4Server.Pool.{i}.Client.{i}. path. */
    const char* path;
    /** The equivalent tr181 compliant Device.DHCPv4.Server.Pool.{i}.Client.{i}. path. */
    const char* tr181_path;
    /** Client Hardware Address/MAC address */
    const char* chaddr;
    /** Whether the client is active or not */
    bool active;
} gmap_dhcp_client_t;

/** @brief An entry in the statically configured addresses. */
typedef struct gmap_dhcp_static_address {
    uint32_t index;
    /** Statically assigned layer 3/ip address. */
    const char* ip_address;
    /** MAC address that this ip address is assigned to. */
    const char* mac_address;
    /** Whether or not this static address entry is currently enabled. */
    bool enable;
} gmap_dhcp_static_address_t;

/** @brief A single address entry for a DHCP client. */
typedef struct gmap_dhcp_address {
    uint32_t index;
    /** The given IP address */
    const char* ip_address;
    /** Whether this address is backed by an active StaticAddress entry within the same pool. */
    bool is_static;
} gmap_dhcp_address_t;

/** @brief A DHCP option (tag, value) pair transmitted by the client. */
typedef struct gmap_dhcp_option {
    uint32_t index;
    /** The numerical tag of this option. */
    uint32_t tag;
    /** The unparsed option value. */
    const char* value;
} gmap_dhcp_option_t;

/** @brief Structure to configure all callbacks.
 *
 * All the pointers passed to the callback functions may be invalidated once the
 * callback function has returned. Therefore, it is not safe to store them for
 * later reuse. If some information must be kept elsewhere, it must be copied.
 */
typedef struct gmap_dhcp_server_cbs {
    void (* on_client_added)(const gmap_eth_dev_dhcp_server_t* server,
                             const gmap_dhcp_client_t* client,
                             void* priv);
    void (* on_client_removed)(const gmap_eth_dev_dhcp_server_t* server,
                               const gmap_dhcp_client_t* client,
                               void* priv);
    void (* on_client_changed)(const gmap_eth_dev_dhcp_server_t* server,
                               const gmap_dhcp_client_t* client,
                               void* priv);

    void (* on_client_address_added)(const gmap_eth_dev_dhcp_server_t* server,
                                     const gmap_dhcp_client_t* client,
                                     const gmap_dhcp_address_t* address,
                                     bool recent,
                                     void* priv);
    void (* on_client_address_removed)(const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_address_t* address,
                                       bool replaced,
                                       void* priv);
    void (* on_client_address_changed)(const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_client_t* client,
                                       const gmap_dhcp_address_t* address,
                                       void* priv);

    void (* on_client_option_added)(const gmap_eth_dev_dhcp_server_t* server,
                                    const gmap_dhcp_client_t* client,
                                    const gmap_dhcp_option_t* option,
                                    void* priv);
    void (* on_client_option_removed)(const gmap_eth_dev_dhcp_server_t* server,
                                      const gmap_dhcp_client_t* client,
                                      const gmap_dhcp_option_t* option,
                                      void* priv);
    void (* on_client_option_changed)(const gmap_eth_dev_dhcp_server_t* server,
                                      const gmap_dhcp_client_t* client,
                                      const gmap_dhcp_option_t* option,
                                      void* priv);

    void (* on_static_address_added)(const gmap_eth_dev_dhcp_server_t* server,
                                     const gmap_dhcp_static_address_t* address,
                                     void* priv);
    void (* on_static_address_removed)(const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_static_address_t* address,
                                       void* priv);
    void (* on_static_address_changed)(const gmap_eth_dev_dhcp_server_t* server,
                                       const gmap_dhcp_static_address_t* address,
                                       void* priv);
} gmap_dhcp_server_cbs_t;


void PRIVATE gmap_eth_dev_dhcp_server_new(gmap_eth_dev_dhcp_server_t** server,
                                          amxb_bus_ctx_t* ctx,
                                          const gmap_dhcp_server_cbs_t* cbs,
                                          void* priv);
void PRIVATE gmap_eth_dev_dhcp_server_delete(gmap_eth_dev_dhcp_server_t** server);
void PRIVATE gmap_eth_dev_dhcp_server_add_pool(gmap_eth_dev_dhcp_server_t* server,
                                               const char* path);
void PRIVATE gmap_eth_dev_dhcp_server_remove_pool(gmap_eth_dev_dhcp_server_t* server,
                                                  const char* path);

typedef void (* gmap_eth_dev_dhcp_server_on_client_address)(const gmap_dhcp_client_t* client,
                                                            const gmap_dhcp_address_t* address,
                                                            void* priv);

/**
 * @brief Invoke the given callback for each address currently associated with @p client
 *
 * Iterates in unspecified order over all address leases currently associated with
 * the given client instance.
 * @param client A DHCP server pool client instance.
 *               Important! The pointer must have been created by a
 *               gmap_eth_dev_dhcp_server instance.
 * @param cb Callback function, executed for each address.
 * @param priv Private data that is passed on to the callback function.
 * @retval 0 on success
 * @retval non-0 when invalid arguments were passed to this function.
 */
int PRIVATE gmap_eth_dev_dhcp_server_client_foreach_address(const gmap_dhcp_client_t* client,
                                                            gmap_eth_dev_dhcp_server_on_client_address cb,
                                                            void* priv);


#ifdef __cplusplus
}
#endif
#endif
