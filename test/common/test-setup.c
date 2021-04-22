#include <stdio.h>

#include <setjmp.h>
#include <cmocka.h>

#include "mock.h"
#include "test-setup.h"


static amxd_dm_t dm;
static amxo_parser_t parser;
static amxb_bus_ctx_t* bus_ctx = NULL;


static void handle_events(void) {
    printf("Handling events ");
    while(amxp_signal_read() == 0) {
        printf(".");
    }
    printf("\n");
}

amxd_dm_t* get_dummy_dm(void) {
    return &dm;
}

amxo_parser_t* get_dummy_parser(void) {
    return &parser;
}

amxb_bus_ctx_t* get_dummy_bus_ctx(void) {
    return bus_ctx;
}


int test_setup(UNUSED void** state) {
    printf("test setup\n");
    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    assert_int_equal(test_register_dummy_be(), 0);

    // Create dummy/fake bus connections
    assert_int_equal(amxb_connect(&bus_ctx, "dummy:/tmp/dummy.sock"), 0);
    amxo_connection_add(&parser, amxb_get_fd(bus_ctx), connection_read,
                        "dummy:/tmp/dummy.sock", AMXO_BUS, bus_ctx);

    _dummy_main(0, &dm, &parser);

    handle_events();

    return 0;
}

int test_teardown(UNUSED void** state) {
    printf("test teardown\n");
    amxd_dm_clean(&dm);
    amxo_parser_clean(&parser);

    test_unregister_dummy_be();

    return 0;
}
