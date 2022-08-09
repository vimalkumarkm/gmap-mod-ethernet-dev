MACHINE = $(shell $(CC) -dumpmachine)

SRCDIR = $(realpath ../../src)
OBJDIR = $(realpath ../../output/$(MACHINE)/coverage)
INCDIR = $(realpath ../../include ../../include_priv)
MOCK_SRCDIR = $(realpath ../common/)

HEADERS = $(wildcard $(INCDIR)/*.h)
SOURCES = $(wildcard $(SRCDIR)/*.c)
SOURCES += $(wildcard $(MOCK_SRCDIR)/*.c)

CFLAGS += -Werror -Wall -Wextra -Wno-attributes\
          --std=gnu99 -g3 -Wmissing-declarations \
		  $(addprefix -I ,$(INCDIR)) -I$(OBJDIR)/.. \
		  -fkeep-inline-functions -fkeep-static-functions \
		  -Wno-format-nonliteral \
		  $(shell pkg-config --cflags cmocka) -pthread

LDFLAGS += -fkeep-inline-functions -fkeep-static-functions \
		   $(shell pkg-config --libs cmocka) \
		   -lamxc -lamxj -lamxp -lamxd -lamxo -lamxb \
		   -lgmap-client -lsahtrace -ldhcpoptions\
		   -ldl -lpthread

WRAP_FUNC=-Wl,--wrap=

MOCK_WRAP = gmap_devices_setLink \
            gmap_devices_unlink \
            gmap_devices_createDevice \
            gmap_device_get \
            gmap_device_set \
            gmap_devices_createDevice_ext \
            gmap_devices_createDeviceOrGetKey \
            gmap_device_setTag \
            gmap_ip_device_delete_address \
            gmap_devices_find \
            gmap_devices_findByMac \
            gmap_query_open_ext \
            gmap_query_close \
			amxb_be_who_has \
			mnl_nlmsg_get_payload_len \
			mnl_nlmsg_get_payload \
			mnl_attr_parse \
			mnl_attr_get_payload \
			mnl_attr_get_payload \
			mnl_socket_open \
			mnl_socket_bind \
			mnl_socket_close \
			mnl_socket_get_fd \
			mnl_socket_close \
			mnl_attr_type_valid \
			mnl_socket_recvfrom \
			mnl_socket_sendto \
			mnl_cb_run \

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))
