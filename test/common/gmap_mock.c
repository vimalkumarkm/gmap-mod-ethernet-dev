#include <amxc/amxc.h>

#include <amxp/amxp.h>
#include <amxp/amxp_signal.h>
#include <amxd/amxd_types.h>

#include <amxb/amxb_types.h>
#include <libmnl/libmnl.h>
#include <linux/netlink.h>
#include <unistd.h>

#include "mock.h"


amxc_var_t* __wrap_gmap_device_get(UNUSED const char* key,
                                   UNUSED uint32_t flags) {
    return NULL;
}

bool __wrap_gmap_device_set(UNUSED const char* key,
                            UNUSED amxc_var_t* values) {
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

bool __wrap_gmap_devices_setLink(UNUSED const char* upper,
                                 UNUSED const char* lower,
                                 UNUSED const char* type) {
    return false;
}

amxb_bus_ctx_t* __wrap_amxb_be_who_has(UNUSED const char* object_path) {
    amxb_bus_ctx_t* rv = NULL;
    rv = (amxb_bus_ctx_t*) mock();
    return rv;
}
