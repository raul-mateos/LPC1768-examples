#include <LPC17xx.h>
#include <stdint.h>

int test_i2c(void);

int main() {
  int ret;

  ret = test_i2c();
  return ret;
}

#include "i2c_lite.h"

static i2c_lite_drv_t bp280_i2c_drv;

#define BP280_REG_ADDR_SIZE 1

#define BMP280_I2C_ADDR     0x76
#define BMP280_REG_ID       0xD0

#define I2C_PORT 0

uint8_t dbg_dev_id;

int test_i2c(void) {
  i2c_lite_drv_t *drv = &bp280_i2c_drv;
  int ret;
  int clock_rate;
  uint8_t dev_id;
  
  clock_rate = 50000; // clock speed to 50 kHz
  ret = i2c_lite_initialize(drv, I2C_PORT, clock_rate);
  ret = i2c_lite_enable(drv, 1);
  
  ret = i2c_lite_mst_rd_block(drv, BMP280_I2C_ADDR, BMP280_REG_ID, BP280_REG_ADDR_SIZE, &dev_id, sizeof(dev_id));
  dbg_dev_id = dev_id;
  
  
  return ret;
}
