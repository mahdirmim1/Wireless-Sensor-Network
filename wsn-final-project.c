#include "contiki.h"
#include "net/nullnet/nullnet.h"
#include "net/netstack.h"
#include "dev/leds.h"
#include "dev/serial-line.h"
#include "arch/dev/sensor/sht11/sht11-sensor.h"
#include "dev/battery-sensor.h"
#include "dev/radio.h"

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>

#ifndef IS_BASE
#define IS_BASE 0
#endif

#ifndef NODE_ID
#define NODE_ID 0
#endif

#define PKT_CMD   1
#define PKT_RESP  2

#define CMD_GET_LED      1
#define CMD_SET_LED      2
#define CMD_GET_TEMP     3
#define CMD_GET_VOLTAGE  4
#define CMD_GET_CHANNEL  5
#define CMD_GET_TXPOWER  6
#define CMD_GET_STATS    7

#define TARGET_ALL       0

typedef struct {
  uint8_t pkt_type;
  uint8_t cmd;
  uint8_t src_node;
  uint8_t target_node;
  uint8_t value;
  uint8_t led_state;
  uint16_t seq;
  int16_t temp_x10;
  uint16_t battery_mv;
  int16_t channel;
  int16_t tx_power;
  uint16_t tx_count;
  uint16_t rx_count;
} wsn_packet_t;

static uint16_t seq_no = 0;
static uint16_t tx_count = 0;
static uint16_t rx_count = 0;

#if !IS_BASE
static uint8_t current_led_state = 0;
#endif

PROCESS(wsn_process, "WSN Final Project");

#if IS_BASE
AUTOSTART_PROCESSES(&serial_line_process, &wsn_process);
#else
AUTOSTART_PROCESSES(&wsn_process);
#endif

static void send_packet(wsn_packet_t *pkt) {
  nullnet_buf = (uint8_t *)pkt;
  nullnet_len = sizeof(wsn_packet_t);
  NETSTACK_NETWORK.output(NULL);
  tx_count++;
}

#if !IS_BASE
static int16_t read_temperature_x10(void) {
  int raw = sht11_sensor.value(SHT11_SENSOR_TEMP);
  return (int16_t)((raw / 10) - 396);
}

static uint16_t read_battery_mv(void) {
  return (uint16_t)battery_sensor.value(0);
}

static int16_t read_radio_channel(void) {
  radio_value_t value;
  if(NETSTACK_RADIO.get_value(RADIO_PARAM_CHANNEL, &value) == RADIO_RESULT_OK) {
    return (int16_t)value;
  }
  return -1;
}

static int16_t read_radio_txpower(void) {
  radio_value_t value;
  if(NETSTACK_RADIO.get_value(RADIO_PARAM_TXPOWER, &value) == RADIO_RESULT_OK) {
    return (int16_t)value;
  }
  return -1;
}

static void set_led_state(uint8_t value) {
  current_led_state = value & 0x07;
  leds_off(LEDS_ALL);
  if(current_led_state & 0x01) { leds_on(LEDS_GREEN); }
  if(current_led_state & 0x02) { leds_on(LEDS_YELLOW); }
  if(current_led_state & 0x04) { leds_on(LEDS_RED); }
}

static void send_response(uint8_t cmd) {
  wsn_packet_t pkt;
  memset(&pkt, 0, sizeof(pkt));
  pkt.pkt_type = PKT_RESP;
  pkt.cmd = cmd;
  pkt.src_node = NODE_ID;
  pkt.target_node = 1;
  pkt.seq = seq_no++;
  pkt.led_state = current_led_state;
  pkt.temp_x10 = read_temperature_x10();
  pkt.battery_mv = read_battery_mv();
  pkt.channel = read_radio_channel();
  pkt.tx_power = read_radio_txpower();
  pkt.tx_count = tx_count;
  pkt.rx_count = rx_count;
  send_packet(&pkt);
}
#endif

#if IS_BASE
static void send_command(uint8_t cmd, uint8_t target, uint8_t value) {
  wsn_packet_t pkt;
  memset(&pkt, 0, sizeof(pkt));
  pkt.pkt_type = PKT_CMD;
  pkt.cmd = cmd;
  pkt.src_node = NODE_ID;
  pkt.target_node = target;
  pkt.value = value;
  pkt.seq = seq_no++;
  send_packet(&pkt);
  printf("[base] sent cmd=%u target=%u value=%u seq=%u\n", cmd, target, value, pkt.seq);
}

static void print_help(void) {
  printf("\nCommands:\n");
  printf("  get-temp\n");
  printf("  get-voltage\n");
  printf("  get-led\n");
  printf("  set-led <0-7>\n");
  printf("  set-led <node_id> <0-7>   example: set-led 3 7\n");
  printf("  get-channel\n");
  printf("  get-tx-power\n");
  printf("  get-stats\n");
  printf("  help\n\n");
}

static void handle_serial_command(char *line) {
  int a, b;
  char *p;
  if(strcmp(line, "get-temp") == 0) {
    send_command(CMD_GET_TEMP, TARGET_ALL, 0);
  } else if(strcmp(line, "get-voltage") == 0) {
    send_command(CMD_GET_VOLTAGE, TARGET_ALL, 0);
  } else if(strcmp(line, "get-led") == 0) {
    send_command(CMD_GET_LED, TARGET_ALL, 0);
  } else if(strcmp(line, "get-channel") == 0) {
    send_command(CMD_GET_CHANNEL, TARGET_ALL, 0);
  } else if(strcmp(line, "get-tx-power") == 0) {
    send_command(CMD_GET_TXPOWER, TARGET_ALL, 0);
  } else if(strcmp(line, "get-stats") == 0) {
    send_command(CMD_GET_STATS, TARGET_ALL, 0);
  } else if(strcmp(line, "help") == 0) {
    print_help();
  } else if(strncmp(line, "set-led ", 8) == 0) {
    p = line + 8;
    while(*p == ' ') { p++; }
    a = atoi(p);
    while(*p != '\0' && *p != ' ') { p++; }
    while(*p == ' ') { p++; }
    if(*p == '\0') {
      if(a >= 0 && a <= 7) { send_command(CMD_SET_LED, TARGET_ALL, (uint8_t)a); }
      else { printf("[base] invalid LED value. Use 0-7.\n"); }
    } else {
      b = atoi(p);
      if(a >= 2 && a <= 5 && b >= 0 && b <= 7) { send_command(CMD_SET_LED, (uint8_t)a, (uint8_t)b); }
      else { printf("[base] invalid per-node command. Use: set-led <node_id> <0-7>\n"); }
    }
  } else {
    printf("[base] unknown command: %s\n", line);
    print_help();
  }
}
#endif

static void input_callback(const void *data, uint16_t len, const linkaddr_t *src, const linkaddr_t *dest) {
  wsn_packet_t rx;
  if(len != sizeof(wsn_packet_t)) { return; }
  memcpy(&rx, data, sizeof(rx));
  rx_count++;
#if IS_BASE
  if(rx.pkt_type == PKT_RESP) {
    switch(rx.cmd) {
    case CMD_GET_TEMP: {
      int temp_int = rx.temp_x10 / 10;
      int temp_dec = rx.temp_x10 % 10;
      if(temp_dec < 0) { temp_dec = -temp_dec; }
      printf("node %u, temperature %d.%dC\n", rx.src_node, temp_int, temp_dec);
      break;
    }
    case CMD_GET_VOLTAGE:
      printf("node %u, voltage %u.%03uV\n", rx.src_node, rx.battery_mv / 1000, rx.battery_mv % 1000);
      break;
    case CMD_GET_LED:
      printf("node %u, led %u\n", rx.src_node, rx.led_state);
      break;
    case CMD_SET_LED:
      printf("node %u, led set to %u\n", rx.src_node, rx.led_state);
      break;
    case CMD_GET_CHANNEL:
      printf("node %u, channel %d\n", rx.src_node, rx.channel);
      break;
    case CMD_GET_TXPOWER:
      printf("node %u, tx_power %d\n", rx.src_node, rx.tx_power);
      break;
    case CMD_GET_STATS:
      printf("node %u, tx_count %u, rx_count %u\n", rx.src_node, rx.tx_count, rx.rx_count);
      break;
    default:
      printf("node %u, unknown response cmd %u\n", rx.src_node, rx.cmd);
      break;
    }
  }
#else
  if(rx.pkt_type == PKT_CMD) {
    if(rx.target_node == TARGET_ALL || rx.target_node == NODE_ID) {
      if(rx.cmd == CMD_SET_LED) { set_led_state(rx.value); }
      send_response(rx.cmd);
    }
  }
#endif
}

PROCESS_THREAD(wsn_process, ev, data) {
  static struct etimer timer;
  PROCESS_BEGIN();
#if !IS_BASE
  SENSORS_ACTIVATE(sht11_sensor);
  SENSORS_ACTIVATE(battery_sensor);
  set_led_state(0);
#endif
  nullnet_set_input_callback(input_callback);
#if IS_BASE
  printf("\n=== WSN FINAL PROJECT BASE STATION STARTED ===\n");
  printf("Node ID = %d\n", NODE_ID);
  print_help();
#else
  printf("\n=== WSN FINAL PROJECT SENSOR NODE STARTED ===\n");
  printf("Node ID = %d\n", NODE_ID);
#endif
  etimer_set(&timer, CLOCK_SECOND * 10);
  while(1) {
    PROCESS_WAIT_EVENT();
#if IS_BASE
    if(ev == serial_line_event_message && data != NULL) { handle_serial_command((char *)data); }
#endif
    if(ev == PROCESS_EVENT_TIMER && data == &timer) {
#if IS_BASE
      printf("[base] ready. tx=%u rx=%u\n", tx_count, rx_count);
#else
      printf("[node %d] alive tx=%u rx=%u led=%u\n", NODE_ID, tx_count, rx_count, current_led_state);
#endif
      etimer_reset(&timer);
    }
  }
  PROCESS_END();
}
