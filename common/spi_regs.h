/* SPI register definitions (RM0008 ch. 25). Kept in its own header so other drivers' edits
 * to stm32f103_regs.h cannot clobber it. Included at the end of stm32f103_regs.h. */
#ifndef SPI_REGS_H
#define SPI_REGS_H
#include <stdint.h>

typedef struct {
    volatile uint32_t CR1, CR2, SR, DR, CRCPR, RXCRCR, TXCRCR, I2SCFGR, I2SPR;
} SPI_TypeDef;

#define SPI_CR1_CPHA      (1u << 0)
#define SPI_CR1_CPOL      (1u << 1)
#define SPI_CR1_MSTR      (1u << 2)
#define SPI_CR1_BR_SHIFT  3u               /* BR[2:0] = bits 5:3 */
#define SPI_CR1_SPE       (1u << 6)
#define SPI_CR1_SSI       (1u << 8)
#define SPI_CR1_SSM       (1u << 9)
#define SPI_SR_RXNE       (1u << 0)
#define SPI_SR_TXE        (1u << 1)
#define SPI_SR_BSY        (1u << 7)
#define RCC_APB2ENR_SPI1EN (1u << 12)
#define RCC_APB1ENR_SPI2EN (1u << 14)

#ifdef HOST_TEST
extern SPI_TypeDef mock_spi1, mock_spi2;
#define SPI1 (&mock_spi1)
#define SPI2 (&mock_spi2)
#else
#define SPI1 ((SPI_TypeDef *)0x40013000UL)
#define SPI2 ((SPI_TypeDef *)0x40003800UL)
#endif
#endif
