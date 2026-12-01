#include <sys/device.h>

#include <stddef.h>

static int nubus_match(struct device* parent, struct device_attach_args* args) {
	return 1;
}

static int nubus_attach(struct device* parent, struct device* self, struct device_attach_args* args) {
	return 0;
}

struct device_driver nubus_driver = {
    "nubus",
    nubus_match,
    nubus_attach,
    NULL,
    NULL,
    NULL};
