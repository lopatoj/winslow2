#include "app/usb.h"
#include "zephyr/sys/util.h"
#include <zephyr/logging/log.h>
#include <zephyr/usb/usbd.h>

LOG_MODULE_REGISTER(usb, LOG_LEVEL_ERR);

USBD_DEVICE_DEFINE(usbd, DEVICE_DT_GET(DT_NODELABEL(zephyr_udc0)), 0x2fe3,
                   0x0001);
USBD_DESC_LANG_DEFINE(usbd_lang);
USBD_DESC_MANUFACTURER_DEFINE(usbd_manufacturer, "Justin Lopato");
USBD_DESC_PRODUCT_DEFINE(usbd_product, "Winslow");
USBD_DESC_CONFIG_DEFINE(fs_cfg_desc, "FS Configuration");
USBD_DESC_CONFIG_DEFINE(hs_cfg_desc, "HS Configuration");

USBD_CONFIGURATION_DEFINE(sample_fs_config, USB_SCD_SELF_POWERED, 125,
                          &fs_cfg_desc);
USBD_CONFIGURATION_DEFINE(sample_hs_config, USB_SCD_SELF_POWERED, 125,
                          &hs_cfg_desc);

struct usbd_desc_node *const descriptors[3] = {&usbd_lang, &usbd_manufacturer,
                                               &usbd_product};

static const char *const blocklist[] = {
    "dfu_dfu",
    NULL,
};

struct usbd_context *setup_usbd() {
  int err;

  for (int i = 0; i < ARRAY_SIZE(descriptors); i++) {
    err = usbd_add_descriptor(&usbd, descriptors[i]);
    if (err) {
      LOG_ERR("Failed to initialize %d descriptor: (%d)",
              descriptors[i]->bDescriptorType, err);
      return NULL;
    }
  }

  if (USBD_SUPPORTS_HIGH_SPEED && usbd_caps_speed(&usbd) == USBD_SPEED_HS) {
    err = usbd_add_configuration(&usbd, USBD_SPEED_HS, &sample_hs_config);
    if (err) {
      LOG_ERR("Failed to add High-Speed configuration");
      return NULL;
    }

    err = usbd_register_all_classes(&usbd, USBD_SPEED_HS, 1, blocklist);
    if (err) {
      LOG_ERR("Failed to add register classes");
      return NULL;
    }

    usbd_device_set_code_triple(&usbd, USBD_SPEED_HS, USB_BCC_MISCELLANEOUS,
                                0x02, 0x01);
  }

  err = usbd_add_configuration(&usbd, USBD_SPEED_FS, &sample_fs_config);
  if (err) {
    LOG_ERR("Failed to add Full-Speed configuration");
    return NULL;
  }

  err = usbd_register_all_classes(&usbd, USBD_SPEED_FS, 1, blocklist);
  if (err) {
    LOG_ERR("Failed to add register classes");
    return NULL;
  }

  usbd_device_set_code_triple(&usbd, USBD_SPEED_FS, USB_BCC_MISCELLANEOUS, 0x02,
                              0x01);
  usbd_self_powered(&usbd, USB_SCD_SELF_POWERED);

  err = usbd_init(&usbd);
  if (err) {
    LOG_ERR("Failed to initialize device support");
    return NULL;
  }

  return &usbd;
}
