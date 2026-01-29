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

#if !defined(__GMAP_ETH_DEV_BRIDGE_H__)
#define __GMAP_ETH_DEV_BRIDGE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_types.h>
#include <amxo/amxo.h>
#include <amxb/amxb_types.h>

#include "gmap_eth_dev_discoping.h"
#include "gmap_eth_dev_dhcp_pool.h"
#include "gmap_eth_dev_bridgeport.h"

typedef struct gmap_eth_dev_bridge gmap_eth_dev_bridge_t;
typedef struct gmap_eth_dev_bridge_collection gmap_eth_dev_bridge_collection_t;

void PRIVATE gmap_eth_dev_bridge_collection_new(gmap_eth_dev_bridge_collection_t** collection,
                                                amxo_parser_t* parser);
void PRIVATE gmap_eth_dev_bridge_collection_delete(gmap_eth_dev_bridge_collection_t** collection);

void PRIVATE gmap_eth_dev_bridge_collection_dhcpserver_available(gmap_eth_dev_bridge_collection_t* collection,
                                                                 amxb_bus_ctx_t* dhcp,
                                                                 gmap_eth_dev_dhcp_pool_t* pool);
void PRIVATE gmap_eth_dev_bridge_collection_bridgeport_available(gmap_eth_dev_bridge_collection_t* collection,
                                                                 gmap_eth_dev_bridgeport_t* bridgeport);
void PRIVATE gmap_eth_dev_bridge_collection_bridging_available(gmap_eth_dev_bridge_collection_t* collection);

const char* PRIVATE gmap_eth_dev_bridge_get_key(const gmap_eth_dev_bridge_t* bridge);
gmap_eth_dev_discoping_t* PRIVATE gmap_eth_dev_bridge_get_discoping(const gmap_eth_dev_bridge_t* bridge);
const char* PRIVATE gmap_eth_dev_bridge_get_netdev_name(const gmap_eth_dev_bridge_t* bridge);
uint32_t PRIVATE gmap_eth_dev_bridge_get_netdev_index(const gmap_eth_dev_bridge_t* bridge);
const char* PRIVATE gmap_eth_dev_bridge_get_mac_address(const gmap_eth_dev_bridge_t* bridge);
const char* PRIVATE gmap_eth_dev_bridge_get_ip_address(const gmap_eth_dev_bridge_t* bridge);
uint32_t PRIVATE gmap_eth_dev_bridge_get_protocol_family(const gmap_eth_dev_bridge_t* bridge);
amxo_parser_t* PRIVATE gmap_eth_dev_bridge_get_parser(const gmap_eth_dev_bridge_t* bridge);

#ifdef __cplusplus
}
#endif
#endif
