#include "app/usb.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <zephyr/audio/midi.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/dt-bindings/input/input-event-codes.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>
#include <zephyr/usb/class/usbd_midi2.h>

#define INPUT_NOTE(code) (code & 0xF)

LOG_MODULE_REGISTER(winslow, LOG_LEVEL_INF);

static const struct device *const midi = DEVICE_DT_GET(DT_NODELABEL(usb_midi));
static struct gpio_dt_spec led =
    GPIO_DT_SPEC_GET_OR(DT_ALIAS(led0), gpios, {0});

struct usbd_context *usbd;

int32_t prev_abs_values[16] = {0.0};

static void on_input(struct input_event *evt, void *user_data) {
  ARG_UNUSED(user_data);
  uint8_t msb, lsb;
  int32_t prev_abs;

  switch (evt->type) {
  case INPUT_EV_KEY:
    usbd_midi_send(midi,
                   UMP_MIDI1_CHANNEL_VOICE(
                       0, evt->value ? UMP_MIDI_NOTE_ON : UMP_MIDI_NOTE_OFF, 0,
                       INPUT_NOTE(evt->code), evt->value ? 127 : 0));
    break;
  case INPUT_EV_REL:
    usbd_midi_send(midi,
                   UMP_MIDI1_CHANNEL_VOICE(
                       0, UMP_MIDI_CONTROL_CHANGE, 0, INPUT_NOTE(evt->code),
                       (CLAMP(evt->value, -63, 63) + 64) & 0x7f));
    break;
  case INPUT_EV_ABS:
    prev_abs = prev_abs_values[evt->code & 0xF];
    prev_abs_values[evt->code & 0xF] = evt->value;
    if (abs(evt->value - prev_abs) < 4) {
      break;
    }
    msb = (evt->value >> 7) & 0x7F;
    lsb = evt->value & 0x7F;
    usbd_midi_send(midi, UMP_MIDI1_CHANNEL_VOICE(0, UMP_MIDI_CONTROL_CHANGE, 0,
                                                 INPUT_NOTE(evt->code), msb));
    usbd_midi_send(midi,
                   UMP_MIDI1_CHANNEL_VOICE(0, UMP_MIDI_CONTROL_CHANGE, 0,
                                           INPUT_NOTE(evt->code) + 32, lsb));
    break;
  default:
    return;
  }
}
INPUT_CALLBACK_DEFINE(NULL, on_input, NULL);

static void on_ready(const struct device *dev, const bool ready) {
  if (led.port) {
    gpio_pin_set_dt(&led, ready);
  }
}

static const struct usbd_midi_ops ops = {
    .ready_cb = on_ready,
};

int main(void) {
  if (!device_is_ready(midi)) {
    LOG_ERR("MIDI device not ready");
    return -1;
  }

  if (led.port) {
    if (gpio_pin_configure_dt(&led, GPIO_OUTPUT)) {
      LOG_ERR("Unable to setup LED, not using it");
      memset(&led, 0, sizeof(led));
    }
  }

  usbd_midi_set_ops(midi, &ops);

  if ((usbd = setup_usbd()) == NULL) {
    LOG_ERR("Failed to enable device support");
    return -1;
  }

  if (usbd_enable(usbd)) {
    LOG_ERR("Failed to enable device support");
    return -1;
  }

  return 0;
}
