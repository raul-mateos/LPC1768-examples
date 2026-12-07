#include "i2c_lite.h"
#include "reg_masks.h"


#define F_CPU (SystemCoreClock)   // From system_LPC17xx.h


//---------

// Forward declaration for support functions:

static void i2c_lite_set_clk(i2c_lite_drv_t *drv, uint32_t clk_rate);
static uint32_t i2c_lite_start(i2c_lite_drv_t *drv);
static void i2c_lite_stop(i2c_lite_drv_t *drv);
static uint32_t i2c_lite_send_byte(i2c_lite_drv_t *drv, uint8_t byte);
static uint32_t i2c_lite_recv_byte(i2c_lite_drv_t *drv, uint8_t *byte, int ack);

//---------

// I2CON register flags:
#define I2C_I2CONx_ACK    0x0004    // Assert acknowledge flag
#define I2C_I2CONx_IFLAG  0x0008    // I2C interrupt flag
#define I2C_I2CONx_STOP   0x0010    // STOP flag
#define I2C_I2CONx_START  0x0020    // START flag
#define I2C_I2CONx_ENABLE 0x0040    // I2C interface enable

#ifndef I2C_DEFAULT_PCLK
  #define I2C_DEFAULT_PCLK  PCLK_CCLK_DIV_2
#endif

// PCLK start bit for each I2C module:
#define PCLK_I2C0_LSB   (14)  // 15:14 PCLK_I2C0
#define PCLK_I2C1_LSB   ( 6)  // 07:06 PCLK_I2C1
#define PCLK_I2C2_LSB   (20)  // 21:20 PCLK_I2C2

// NOTE:
// Port 0 pins 27 and 28 should be set up using the I2CPADCFG register if they
// are used for an I2C-bus. Bits 27 and 28 of PINMODE_OD0 do not have any affect
// on these pins, they are special open drain I2C-bus compatible pins.

#define SDA_FAST_DRV        0x0001
#define SDA_GLITCH_FILTER   0x0002
#define SCL_FAST_DRV        0x0004
#define SCL_GLITCH_FILTER   0x0008

int i2c_lite_initialize(i2c_lite_drv_t *drv, int id, int clock_rate) {
  int ret = 0;
  switch(id) {
    case 0:
      drv->base_addr = LPC_I2C0_BASE;
      LPC_SC->PCONP |= PCI2C0;          // I2C0 power On
      LPC_SC->PCLKSEL0 &= ~PCLK_I2C0_MASK;
      LPC_SC->PCLKSEL0 |= (I2C_DEFAULT_PCLK << PCLK_I2C0_LSB);
      
      // set P0.27 and P0.28 as I2C0 SDA and SCL function
      // P0.27 and P0.28 are open-drain for I2C-bus compliance
      LPC_PINCON->PINSEL1 &= ~((0x3 << 22) | (0x3 << 24));
      LPC_PINCON->PINSEL1 |=  ((0x1 << 22) | (0x1 << 24));
      // The pin mode cannot be selected for pins P0.27 and P0.28. Pins P0.27
      // and P0.28 are dedicated I2C open-drain pins without pull-up/down
#ifdef FAST_MODE_PLUS
      LPC_PINCON->I2CPADCFG |=  (SDA_FAST_DRV | SCL_FAST_DRV);
#else
      LPC_PINCON->I2CPADCFG &= ~(SDA_FAST_DRV | SCL_FAST_DRV);
#endif
      break;

    case 1:
      drv->base_addr = LPC_I2C1_BASE;
      LPC_SC->PCONP |= PCI2C1;          // I2C1 power On
      LPC_SC->PCLKSEL1 &= ~PCLK_I2C1_MASK;
      LPC_SC->PCLKSEL1 |= (I2C_DEFAULT_PCLK << PCLK_I2C1_LSB);
      
      // set P0.0 and P0.1 as I2C1 SDA and SCL function
      LPC_PINCON->PINSEL0   &= ~((0x3 <<  0) | (0x3 <<  2));
      LPC_PINCON->PINSEL0   |=  ((0x3 <<  0) | (0x3 <<  2));
      // set P0.0 and P0.1 mode as neither pull-up nor pull-down resistor
      LPC_PINCON->PINMODE0  &= ~((0x3 <<  0) | (0x3 <<  2));
      LPC_PINCON->PINMODE0  |=  ((0x2 <<  0) | (0x2 <<  2));
      // set P0.0 and P0.1 mode as open drain mode
      LPC_PINCON->PINMODE_OD0 |= ((0x1 <<  0) | (0x1 <<  1));
      break;

    case 2:
      drv->base_addr = LPC_I2C2_BASE;
      LPC_SC->PCONP |= PCI2C2;          // I2C2 power On
      LPC_SC->PCLKSEL1 &= ~PCLK_I2C2_MASK;
      LPC_SC->PCLKSEL1 |= (I2C_DEFAULT_PCLK << PCLK_I2C2_LSB);
      
      // set P0.10 and P0.11 as I2C1 SDA and SCL function
      LPC_PINCON->PINSEL0   &= ~((0x3 << 20) | (0x3 << 22));
      LPC_PINCON->PINSEL0   |=  ((0x3 << 20) | (0x3 << 22));
      // set P0.10 and P0.11 mode as neither pull-up nor pull-down resistor
      LPC_PINCON->PINMODE0  &= ~((0x3 << 20) | (0x3 << 22));
      LPC_PINCON->PINMODE0  |=  ((0x2 << 20) | (0x2 << 22));
      // set P0.10 and P0.11 mode as open drain mode
      LPC_PINCON->PINMODE_OD0 |= ((0x1 << 10) | (0x1 << 11));
      break;

    default:
      ret = -1;   // Invalid ID
  }
  
  if (!ret) {
    LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;
    drv->pclk_freq = F_CPU/2;

    i2c_lite_set_clk(drv, clock_rate);          // Set clock rate
    i2c_regs->I2CONCLR =  I2C_I2CONx_ACK    |   // Set I2C operation to default
                          I2C_I2CONx_START  |
                          I2C_I2CONx_ENABLE;
  }

  return ret;
}

int i2c_lite_close(i2c_lite_drv_t *drv) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;
  int ret = 0;

  switch(drv->base_addr) {
    case LPC_I2C0_BASE:
      i2c_regs->I2CONCLR = I2C_I2CONx_ENABLE;
      LPC_SC->PCONP &= ~PCI2C0;   // I2C0 power off
      break;
    case LPC_I2C1_BASE:
      i2c_regs->I2CONCLR = I2C_I2CONx_ENABLE;
      LPC_SC->PCONP &= ~PCI2C1;   // I2C1 power off
      break;
    case LPC_I2C2_BASE:
      i2c_regs->I2CONCLR = I2C_I2CONx_ENABLE;
      LPC_SC->PCONP &= ~PCI2C2;   // I2C2 power off
      break;
    default:
      ret = -1;  // Invalid base address
  }
  return ret;
}

int i2c_lite_enable(i2c_lite_drv_t *drv, int enable) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;
  if (enable) {
    i2c_regs->I2CONSET = I2C_I2CONx_ENABLE;
  }
  else {
    i2c_regs->I2CONCLR = I2C_I2CONx_ENABLE;
  }
  return 0;
}

int i2c_lite_mst_wr_block(i2c_lite_drv_t *drv, int slv_i2c_addr, int dev_addr, size_t dev_addr_size, const void *tx_data, size_t n_tx) {
  const uint8_t *src;
  size_t rem_bytes;
  uint8_t i2c_cmd, i2c_status;
  int err_code;

  err_code = 0;
  
  // 1. Send start command
  i2c_status = i2c_lite_start(drv);
  if ( !((i2c_status == I2C_I2STAT_M_TX_START) || (i2c_status == I2C_I2STAT_M_TX_RESTART)) ) {
    err_code = I2C_ERR_START;
    i2c_lite_stop(drv);
    return err_code;
  }

  if ((tx_data != NULL) && (n_tx > 0)) {
    // 2. Send slave address + WR direction bit = 0
    i2c_cmd = ((uint8_t) slv_i2c_addr) << 1;
    i2c_status = i2c_lite_send_byte(drv, i2c_cmd);
    if (i2c_status != I2C_I2STAT_M_TX_SLAW_ACK) {
      err_code = I2C_ERR_SLV_ADDR;
      i2c_lite_stop(drv);
      return err_code;
    }

    // 3. Send device address:
    src = (const uint8_t *) &dev_addr;
    for(rem_bytes = dev_addr_size; rem_bytes > 0; rem_bytes--) {
      i2c_status = i2c_lite_send_byte(drv, *src++);
      if (i2c_status != I2C_I2STAT_M_TX_DAT_ACK) {
        err_code = I2C_ERR_NO_ACK;
        i2c_lite_stop(drv);
        return err_code;
      }
    }
    
    // 4. Send a number of data bytes:
    src = (const uint8_t *) tx_data;
    for(rem_bytes = n_tx; rem_bytes > 0; rem_bytes--) {
      i2c_status = i2c_lite_send_byte(drv, *src++);
      if (i2c_status != I2C_I2STAT_M_TX_DAT_ACK) {
        err_code = I2C_ERR_NO_ACK;
        i2c_lite_stop(drv);
        return err_code;
      }
    }
  }

  // 5. Send stop command
  i2c_lite_stop(drv);
  return err_code;
}

int i2c_lite_mst_rd_block(i2c_lite_drv_t *drv, int slv_i2c_addr, int dev_addr, size_t dev_addr_size, void *rx_data, size_t n_rx) {
  const uint8_t *src;
  size_t rem_bytes;
  uint8_t i2c_cmd, i2c_status;
  int err_code;

  err_code = 0;
  
  // 1. Send start command
  i2c_status = i2c_lite_start(drv);
  if ( !((i2c_status == I2C_I2STAT_M_TX_START) || (i2c_status == I2C_I2STAT_M_TX_RESTART)) ) {
    err_code = I2C_ERR_START;
    i2c_lite_stop(drv);
    return err_code;
  }

  // 2. Send slave address + WR direction bit = 0
  i2c_cmd = ((uint8_t) slv_i2c_addr) << 1;
  i2c_status = i2c_lite_send_byte(drv, i2c_cmd);
  if (i2c_status != I2C_I2STAT_M_TX_SLAW_ACK) {
    err_code = I2C_ERR_SLV_ADDR;
    i2c_lite_stop(drv);
    return err_code;
  }

  // 3. Send device address:
  src = (const uint8_t *) &dev_addr;
  for(rem_bytes = dev_addr_size; rem_bytes > 0; rem_bytes--) {
    i2c_status = i2c_lite_send_byte(drv, *src++);
    if (i2c_status != I2C_I2STAT_M_TX_DAT_ACK) {
      err_code = I2C_ERR_NO_ACK;
      i2c_lite_stop(drv);
      return err_code;
    }
  }
  
  if ((rx_data != NULL) && (n_rx > 0)) {
    uint8_t *dst;
    uint8_t rx_status;
    int send_ack;

    // 4. Send repeat start
    i2c_status = i2c_lite_start(drv);
    if ( !((i2c_status == I2C_I2STAT_M_RX_START) || (i2c_status == I2C_I2STAT_M_RX_RESTART)) ) {
      err_code = I2C_ERR_RESTART;
      i2c_lite_stop(drv);
      return err_code;
    }

    // 5. Send slave address + RD direction bit = 1
    i2c_cmd = (((uint8_t) slv_i2c_addr) << 1) | I2C_CMD_RD;
    i2c_status = i2c_lite_send_byte(drv, i2c_cmd);
    if (i2c_status != I2C_I2STAT_M_RX_SLAR_ACK) {
      err_code = I2C_ERR_SLV_ADDR;
      i2c_lite_stop(drv);
      return err_code;
    }

    // 6. Receive a number of data bytes:
    dst = (uint8_t *) rx_data;
    for(rem_bytes = n_rx; rem_bytes > 0; rem_bytes--) {
      send_ack  = (rem_bytes > 1);
      rx_status = (rem_bytes > 1)? I2C_I2STAT_M_RX_DAT_ACK : I2C_I2STAT_M_RX_DAT_NACK;
      // Issue an ACK signal for next data frame
      i2c_status = i2c_lite_recv_byte(drv, dst++, send_ack);
      if (i2c_status != rx_status) {
        err_code = I2C_ERR_RX;
        i2c_lite_stop(drv);
        return err_code;
      }
    }
  }
  
  // 7. Send stop command
  i2c_lite_stop(drv);
  return err_code;
}

//--------------------------------------------------------

// Support functions:

/**********************************************************************
 * @brief     Generate a start condition on I2C bus (in master mode only)
 * @param[in] I2Cx: I2C peripheral selected, should be:
 *            - LPC_I2C0
 *            - LPC_I2C1
 *            - LPC_I2C2
 * @return    value of I2C status register after generate a start condition
 *********************************************************************/

static uint32_t i2c_lite_start(i2c_lite_drv_t *drv) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;

  // NOTE: The SI bit should be cleared only after the required bit(s) has 
  // (have) been set and the value in I2DAT has been loaded or read.
  if (i2c_regs->I2CONSET & I2C_I2CONx_IFLAG) {
    i2c_regs->I2CONSET = I2C_I2CONx_START;  // gen start bit ...
    i2c_regs->I2CONCLR = I2C_I2CONx_IFLAG;  // ... clear SI
  }
  else {
    i2c_regs->I2CONSET = I2C_I2CONx_START;  // gen start bit ...
  }
  // 2. Wait for the START bit transmission to finish
  while (!(i2c_regs->I2CONSET & I2C_I2CONx_IFLAG));
  // 3. Clear the STA bit so it doesn't trigger repeated START conditions
  i2c_regs->I2CONCLR = I2C_I2CONx_START;
  // 4. Return the masked status code (bits 7:3)
  return (i2c_regs->I2STAT & I2C_STAT_CODE_BITMASK);
}

/**********************************************************************
 * @brief     Generate a stop condition on I2C bus (in master mode only)
 * @param[in] I2Cx: I2C peripheral selected, should be:
 *            - LPC_I2C0
 *            - LPC_I2C1
 *            - LPC_I2C2
 * @return    None
 *********************************************************************/
static void i2c_lite_stop(i2c_lite_drv_t *drv) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;

  // Make sure start bit is not active
  if (i2c_regs->I2CONSET & I2C_I2CONx_START) {
    i2c_regs->I2CONCLR = I2C_I2CONx_START;
  }
  i2c_regs->I2CONSET = I2C_I2CONx_STOP;   // gen stop bit ...
  i2c_regs->I2CONCLR = I2C_I2CONx_IFLAG;  // ... clear SI
}

/**********************************************************************
 * @brief     Send a byte
 * @param[in] I2Cx: I2C peripheral selected, should be:
 *            - LPC_I2C0
 *            - LPC_I2C1
 *            - LPC_I2C2
 * @param[in] byte: number of byte
 * @return    value of I2C status register after sending
 *********************************************************************/

static uint32_t i2c_lite_send_byte(i2c_lite_drv_t *drv, uint8_t byte) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;

  // Make sure start bit is not active
  if (i2c_regs->I2CONSET & I2C_I2CONx_START) {
    i2c_regs->I2CONCLR = I2C_I2CONx_START;
  }

  i2c_regs->I2DAT = byte;                 // write the byte to send,
  i2c_regs->I2CONCLR = I2C_I2CONx_IFLAG;  // then clear SI
  while (!(i2c_regs->I2CONSET & I2C_I2CONx_IFLAG)); // Wait for complete

  return (i2c_regs->I2STAT & I2C_STAT_CODE_BITMASK);
}


/**********************************************************************
 * @brief       Get a byte
 * @param[in]   I2Cx: I2C peripheral selected, should be:
 *              - LPC_I2C0
 *              - LPC_I2C1
 *              - LPC_I2C2
 * @param[out]  retdat  pointer to return data
 * @param[in]   ack     assert acknowledge or not, should be: TRUE/FALSE
 * @return      value of I2C status register after sending
 *********************************************************************/

static uint32_t i2c_lite_recv_byte(i2c_lite_drv_t *drv, uint8_t *byte, int ack) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;

  if (ack) {
    i2c_regs->I2CONSET = I2C_I2CONx_ACK;
  }
  else {
    i2c_regs->I2CONCLR = I2C_I2CONx_ACK;
  }
  i2c_regs->I2CONCLR = I2C_I2CONx_IFLAG;            // clear SI to receive
  while (!(i2c_regs->I2CONSET & I2C_I2CONx_IFLAG)); // Wait for complete
  *byte = (uint8_t) i2c_regs->I2DAT;

  return (i2c_regs->I2STAT & I2C_STAT_CODE_BITMASK);
}

/**********************************************************************
 * @brief     Setup clock rate for I2C peripheral
 * @param[in] I2Cx: I2C peripheral selected, should be:
 *            - LPC_I2C0
 *            - LPC_I2C1
 *            - LPC_I2C2
 * @param[in] target_clock : clock of SSP (Hz)
 * @return    None
 ***********************************************************************/

static void i2c_lite_set_clk(i2c_lite_drv_t *drv, uint32_t clk_rate) {
  LPC_I2C_TypeDef *i2c_regs = (LPC_I2C_TypeDef *) drv->base_addr;
  if (i2c_regs != NULL) {
    uint32_t scl_div_factor;
    scl_div_factor = drv->pclk_freq/clk_rate;
    // Assume a 50% duty cycle for SCLK
    i2c_regs->I2SCLH = (uint16_t) (scl_div_factor/2);
    i2c_regs->I2SCLL = (uint16_t) (scl_div_factor - i2c_regs->I2SCLH);
  }
}
