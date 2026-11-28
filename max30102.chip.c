#include "wokwi-api.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct {
  i2c_dev_t i2c;

  uint8_t reg_addr;

  uint32_t heart_rate_attr;
  uint32_t spo2_attr;

} chip_state_t;


// =====================================================
// I2C CONNECT
// =====================================================

static bool on_i2c_connect(
  void *user_data,
  uint32_t address,
  bool read
) {
  return true;
}


// =====================================================
// I2C READ
// =====================================================

static uint8_t on_i2c_read(void *user_data) {

  chip_state_t *chip =
    (chip_state_t *)user_data;


  // ---------------------------------------------------
  // Custom simulation registers
  //
  // 0x00 = Heart Rate
  // 0x01 = SpO2
  // 0xFF = MAX30102 Part ID
  // ---------------------------------------------------

  switch (chip->reg_addr) {

    case 0x00:
      return (uint8_t)attr_read(
        chip->heart_rate_attr
      );


    case 0x01:
      return (uint8_t)attr_read(
        chip->spo2_attr
      );


    case 0xFF:
      // MAX30102 part ID
      return 0x15;


    default:
      return 0x00;
  }
}


// =====================================================
// I2C WRITE
// =====================================================

static bool on_i2c_write(
  void *user_data,
  uint8_t data
) {

  chip_state_t *chip =
    (chip_state_t *)user_data;

  // Treat received byte as register address
  chip->reg_addr = data;

  return true;
}


// =====================================================
// I2C DISCONNECT
// =====================================================

static void on_i2c_disconnect(void *user_data) {
}


// =====================================================
// CHIP INITIALIZATION
// =====================================================

void chip_init(void) {

  chip_state_t *chip =
    malloc(sizeof(chip_state_t));


  if (!chip) {
    return;
  }


  // ---------------------------------------------------
  // Initial register
  // ---------------------------------------------------

  chip->reg_addr = 0;


  // ---------------------------------------------------
  // Interactive controls
  // ---------------------------------------------------

  chip->heart_rate_attr =
    attr_init("heartRate", 78);


  chip->spo2_attr =
    attr_init("spo2", 97);


  // ---------------------------------------------------
  // Initialize I2C pins
  // ---------------------------------------------------

  pin_t scl =
    pin_init("SCL", INPUT);

  pin_t sda =
    pin_init("SDA", INPUT);


  // ---------------------------------------------------
  // I2C configuration
  // ---------------------------------------------------

  const i2c_config_t i2c_config = {

    .user_data = chip,

    .address = 0x57,

    .scl = scl,

    .sda = sda,

    .connect = on_i2c_connect,

    .read = on_i2c_read,

    .write = on_i2c_write,

    .disconnect = on_i2c_disconnect

  };


  chip->i2c =
    i2c_init(&i2c_config);


  printf(
    "MAX30102 simulator initialized at 0x57\n"
  );
}