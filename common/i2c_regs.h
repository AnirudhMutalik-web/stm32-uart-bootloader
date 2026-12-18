/* I2C register definitions (RM0008 ch. 26). Own header, included at the end of stm32f103_regs.h. */
#ifndef I2C_REGS_H
#define I2C_REGS_H
#include <stdint.h>

typedef struct {
    volatile uint32_t CR1, CR2, OAR1, OAR2, DR, SR1, SR2, CCR, TRISE;
} I2C_TypeDef;

#define I2C_CR1_PE        (1u << 0)
#define I2C_CR1_START     (1u << 8)
#define I2C_CR1_STOP      (1u << 9)
#define I2C_CR1_ACK       (1u << 10)
#define I2C_CR1_POS       (1u << 11)
#define I2C_CR1_SWRST     (1u << 15)
#define I2C_CR2_FREQ_MASK 0x3Fu
#define I2C_SR1_SB        (1u << 0)
#define I2C_SR1_ADDR      (1u << 1)
#define I2C_SR1_BTF       (1u << 2)
#define I2C_SR1_RXNE      (1u << 6)
#define I2C_SR1_TXE       (1u << 7)
#define I2C_SR1_AF        (1u << 10)
#define I2C_SR2_BUSY      (1u << 1)
#define I2C_CCR_FS        (1u << 15)
#define RCC_APB1ENR_I2C1EN (1u << 21)
#define RCC_APB1ENR_I2C2EN (1u << 22)

#ifdef HOST_TEST
extern I2C_TypeDef mock_i2c1, mock_i2c2;
#define I2C1 (&mock_i2c1)
#define I2C2 (&mock_i2c2)
#else
#define I2C1 ((I2C_TypeDef *)0x40005400UL)
#define I2C2 ((I2C_TypeDef *)0x40005800UL)
#endif
#endif
