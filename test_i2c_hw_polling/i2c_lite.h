#ifndef I2C_LITE_H
#define I2C_LITE_H

#include <stdint.h>
#include <stddef.h>

#include <LPC17xx.h>

#ifdef __cplusplus
extern "C"
{
#endif

// --------------------- BIT DEFINITIONS --------------------------------------

#define I2C_CMD_WR  0x00
#define I2C_CMD_RD  0x01

/**********************************************************************
 * I2C Control Set register description
 *********************************************************************/
 
#define I2C_I2CONSET_AA       (0x04)  // Assert acknowledge flag
#define I2C_I2CONSET_SI       (0x08)  // I2C interrupt flag
#define I2C_I2CONSET_STO      (0x10)  // STOP flag
#define I2C_I2CONSET_STA      (0x20)  // START flag
#define I2C_I2CONSET_I2EN     (0x40)  // I2C interface enable

/**********************************************************************
 * I2C Control Clear register description
 *********************************************************************/
#define I2C_I2CONCLR_AAC      (0x04)  // Assert acknowledge Clear bit
#define I2C_I2CONCLR_SIC      (0x08)  // I2C interrupt Clear bit
#define I2C_I2CONCLR_STAC     (0x20)  // START flag Clear bit
#define I2C_I2CONCLR_I2ENC    (0x40)  // I2C interface Disable bit

/**********************************************************************
 * I2C Status Code definition (I2C Status register)
 *********************************************************************/

#define I2C_STAT_CODE_BITMASK     (0xF8)    // Return Code in I2C status register

// I2C RETURN STATUS CODE DEFINITIONS:
#define I2C_I2STAT_NO_INF         (0xF8)    // No relevant information

// Master transmit mode:
#define I2C_I2STAT_M_TX_START     (0x08)    // A start condition has been transmitted
#define I2C_I2STAT_M_TX_RESTART   (0x10)    // A repeat start condition has been transmitted
#define I2C_I2STAT_M_TX_SLAW_ACK  (0x18)    // SLA+W has been transmitted, ACK has been received
#define I2C_I2STAT_M_TX_SLAW_NACK (0x20)    // SLA+W has been transmitted, NACK has been received
#define I2C_I2STAT_M_TX_DAT_ACK   (0x28)    // Data has been transmitted, ACK has been received
#define I2C_I2STAT_M_TX_DAT_NACK  (0x30)    // Data has been transmitted, NACK has been received
#define I2C_I2STAT_M_TX_ARB_LOST  (0x38)    // Arbitration lost in SLA+R/W or Data bytes

// Master receive mode:
#define I2C_I2STAT_M_RX_START     (0x08)    // A start condition has been transmitted
#define I2C_I2STAT_M_RX_RESTART   (0x10)    // A repeat start condition has been transmitted
#define I2C_I2STAT_M_RX_ARB_LOST  (0x38)    // Arbitration lost
#define I2C_I2STAT_M_RX_SLAR_ACK  (0x40)    // SLA+R has been transmitted, ACK has been received
#define I2C_I2STAT_M_RX_SLAR_NACK (0x48)    // SLA+R has been transmitted, NACK has been received
#define I2C_I2STAT_M_RX_DAT_ACK   (0x50)    // Data has been received, ACK has been returned
#define I2C_I2STAT_M_RX_DAT_NACK  (0x58)    // Data has been received, NACK has been return

//-------------------------------------------------------------

// API: Error codes:
#define I2C_ERR_START     10  // Start error
#define I2C_ERR_RESTART   11  // Restart error
#define I2C_ERR_SLV_ADDR  12  // Slave error
#define I2C_ERR_NO_ACK    13  // No ack error
#define I2C_ERR_RX        14  // Receive error

typedef struct {
  uint32_t base_addr;
  uint32_t pclk_freq;
} i2c_lite_drv_t;

int i2c_lite_initialize(i2c_lite_drv_t *drv, int id, int clock_rate);
int i2c_lite_enable(i2c_lite_drv_t *drv, int enable);
int i2c_lite_mst_wr_block(i2c_lite_drv_t *drv, int slv_i2c_addr, int dev_addr, size_t dev_addr_size, const void *tx_data, size_t n_tx);
int i2c_lite_mst_rd_block(i2c_lite_drv_t *drv, int slv_i2c_addr, int dev_addr, size_t dev_addr_size, void *rx_data, size_t n_rx);

#ifdef __cplusplus
}
#endif

#endif // I2C_LITE_H

