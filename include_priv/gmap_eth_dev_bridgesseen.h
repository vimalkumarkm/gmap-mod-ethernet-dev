#ifndef __GMAP_ETH_DEV_BRIDGESSEEN_H__
#define __GMAP_ETH_DEV_BRIDGESSEEN_H__

#ifdef __cplusplus
extern "C"
{
#endif

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <stdbool.h>

#define GMAP_CONFIG_MODULE_NAME "mod-eth-dev"
#define GMAP_CONFIG_BRIDGES_PREFIX "WaitForBridges-"


typedef struct gmap_eth_dev_bridgesseen gmap_eth_dev_bridgesseen_t;

void PRIVATE gmap_eth_dev_bridgesseen_new(gmap_eth_dev_bridgesseen_t** bridgesseen);
void PRIVATE gmap_eth_dev_bridgesseen_delete(gmap_eth_dev_bridgesseen_t** bridgesseen);
amxc_var_t* PRIVATE gmap_eth_dev_bridgesseen_get_bridges_to_wait_for(const char* ip_protocol_name);
bool PRIVATE gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(gmap_eth_dev_bridgesseen_t* bridgesseen);
void PRIVATE gmap_eth_dev_bridgesseen_mark_seen(gmap_eth_dev_bridgesseen_t* bridgesseen, const char* bridge, const char* ip);

#ifdef __cplusplus
}
#endif

#endif
