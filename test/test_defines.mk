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
		   -lgmap-client -lsahtrace -ldhcpoptions -lgmap-ext \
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
            gmap_device_setName \
            gmap_ip_device_delete_address \
            gmap_ip_device_add_address \
            gmap_ip_device_get_address \
            gmap_ip_device_set_address \
            gmap_devices_find \
            gmap_devices_findByMac \
            gmap_devices_findByIp \
            gmap_query_open_ext \
            gmap_query_close \
            gmap_device_setActive \
            gmap_device_clearTag \
            gmap_device_setName \
			amxb_be_who_has \
            gmap_ext_discoping_new \
            gmap_ext_discoping_delete \
            gmap_ext_discoping_open \
            gmap_ext_discoping_close \
            gmap_ext_discoping_set_on_up_cb \
            gmap_ext_discoping_set_on_down_cb \
            gmap_ext_discoping_set_on_collision_cb \
            gmap_ext_discoping_set_userdata \
            gmap_ext_discoping_verify \
            gmap_ext_discoping_verify_once \
            gmap_ext_discoping_mark_seen_network \
            gmap_ext_discoping_set_periodic_reverify_enabled \

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))
