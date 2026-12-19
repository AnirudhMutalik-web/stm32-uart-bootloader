/* Minimal STM32F103 register definitions (RM0008).
 * On target: real peripheral addresses.
 * With -DHOST_TEST: "peripherals" are plain structs in RAM so unit tests
 * can inspect exactly what the driver wrote. */
#ifndef STM32F103_REGS_H
#define STM32F103_REGS_H

#include <stdint.h>

typedef struct {
    volatile uint32_t CRL, CRH, IDR, ODR, BSRR, BRR, LCKR;
} GPIO_TypeDef;

typedef struct {
    volatile uint32_t CR, CFGR, CIR, APB2RSTR, APB1RSTR,
                      AHBENR, APB2ENR, APB1ENR, BDCR, CSR;
} RCC_TypeDef;

typedef struct {
    volatile uint32_t ACR, KEYR, OPTKEYR, SR, CR, AR, RESERVED, OBR, WRPR;
} FLASH_TypeDef;

typedef struct {
    volatile uint32_t CTRL, LOAD, VAL, CALIB;
} SysTick_TypeDef;

typedef struct {
    volatile uint32_t SR, DR, BRR, CR1, CR2, CR3, GTPR;
} USART_TypeDef;

typedef struct {
    volatile uint32_t ISER[8];
} NVIC_TypeDef;

typedef struct {
    volatile uint32_t CR1, CR2, SMCR, DIER, SR, EGR, CCMR1, CCMR2, CCER,
                      CNT, PSC, ARR, RESERVED1, CCR[4], RESERVED2, DCR, DMAR;
} TIM_TypeDef;

typedef struct {
    volatile uint32_t IMR, EMR, RTSR, FTSR, SWIER, PR;
} EXTI_TypeDef;

typedef struct {
    volatile uint32_t EVCR, MAPR, EXTICR[4], RESERVED0, MAPR2;
} AFIO_TypeDef;

#define RCC_APB2ENR_AFIOEN (1u << 0)

typedef struct {
    volatile uint32_t SR, CR1, CR2, SMPR1, SMPR2, JOFR1, JOFR2, JOFR3, JOFR4,
                      HTR, LTR, SQR1, SQR2, SQR3, JSQR, JDR1, JDR2, JDR3, JDR4, DR;
} ADC_TypeDef;

/* ADC bits (RM0008 ch. 11) */
#define ADC_SR_EOC            (1u << 1)
#define ADC_CR2_ADON          (1u << 0)
#define ADC_CR2_CAL           (1u << 2)
#define ADC_CR2_RSTCAL        (1u << 3)
#define ADC_CR2_EXTSEL_SWSTART (7u << 17)
#define ADC_CR2_EXTTRIG       (1u << 20)
#define ADC_CR2_SWSTART       (1u << 22)
#define ADC_CR2_TSVREFE       (1u << 23)
#define RCC_APB2ENR_ADC1EN    (1u << 9)
#define RCC_CFGR_ADCPRE_MASK  (3u << 14)
#define RCC_CFGR_ADCPRE_DIV6  (2u << 14)

/* General-purpose timer bits (TIM2/3/4) */
#define TIM_CR1_CEN     (1u << 0)
#define TIM_CR1_ARPE    (1u << 7)
#define TIM_EGR_UG      (1u << 0)
#define TIM_CCMR_PWM1_PRELOAD 0x68u      /* OCxM = 110 (PWM mode 1), OCxPE = 1 */
#define RCC_APB1ENR_TIM2EN (1u << 0)     /* TIM3 = bit 1, TIM4 = bit 2 */

/* USART bits */
#define USART_SR_PE     (1u << 0)
#define USART_SR_FE     (1u << 1)
#define USART_SR_NE     (1u << 2)
#define USART_SR_ORE    (1u << 3)
#define USART_SR_RXNE   (1u << 5)
#define USART_SR_TXE    (1u << 7)
#define USART_CR1_RE     (1u << 2)
#define USART_CR1_TE     (1u << 3)
#define USART_CR1_RXNEIE (1u << 5)
#define USART_CR1_UE     (1u << 13)
/* RCC enable bits */
#define RCC_APB2ENR_USART1EN (1u << 14)
#define RCC_APB1ENR_USART2EN (1u << 17)   /* USART3 = bit 18 */

/* RCC bits */
#define RCC_CR_HSEON      (1u << 16)
#define RCC_CR_HSERDY     (1u << 17)
#define RCC_CR_PLLON      (1u << 24)
#define RCC_CR_PLLRDY     (1u << 25)
#define RCC_CFGR_SW_MASK  (3u << 0)
#define RCC_CFGR_SW_PLL   (2u << 0)
#define RCC_CFGR_SWS_MASK (3u << 2)
#define RCC_CFGR_SWS_PLL  (2u << 2)
#define RCC_CFGR_PPRE1_MASK (7u << 8)
#define RCC_CFGR_PPRE1_DIV2 (4u << 8)
#define RCC_CFGR_PLLSRC   (1u << 16)
#define RCC_CFGR_PLLMUL_MASK (0xFu << 18)
#define RCC_CFGR_PLLMUL9  (7u << 18)
/* FLASH ACR bits */
#define FLASH_ACR_LATENCY_MASK (7u << 0)
#define FLASH_ACR_LATENCY_2    (2u << 0)
#define FLASH_ACR_PRFTBE       (1u << 4)
/* FLASH control and status bits (RM0008 ch. 3) */
#define FLASH_KEY1        0x45670123u
#define FLASH_KEY2        0xCDEF89ABu
#define FLASH_SR_BSY      (1u << 0)
#define FLASH_SR_PGERR    (1u << 2)
#define FLASH_SR_WRPRTERR (1u << 4)
#define FLASH_SR_EOP      (1u << 5)
#define FLASH_CR_PG       (1u << 0)
#define FLASH_CR_PER      (1u << 1)
#define FLASH_CR_STRT     (1u << 6)
#define FLASH_CR_LOCK     (1u << 7)
/* SysTick CTRL bits */
#define SYSTICK_CTRL_ENABLE    (1u << 0)
#define SYSTICK_CTRL_TICKINT   (1u << 1)
#define SYSTICK_CTRL_CLKSOURCE (1u << 2)

#define RCC_APB2ENR_IOPAEN (1u << 2)   /* GPIOB = bit 3, GPIOC = bit 4 */

#ifdef HOST_TEST
extern GPIO_TypeDef mock_gpioa, mock_gpiob, mock_gpioc;
extern RCC_TypeDef  mock_rcc;
extern FLASH_TypeDef mock_flash;
extern SysTick_TypeDef mock_systick;
extern USART_TypeDef mock_usart1, mock_usart2, mock_usart3;
extern NVIC_TypeDef mock_nvic;
extern TIM_TypeDef mock_tim2, mock_tim3, mock_tim4;
extern EXTI_TypeDef mock_exti;
extern AFIO_TypeDef mock_afio;
extern ADC_TypeDef mock_adc1;
#define GPIOA (&mock_gpioa)
#define GPIOB (&mock_gpiob)
#define GPIOC (&mock_gpioc)
#define RCC   (&mock_rcc)
#define FLASH (&mock_flash)
#define SysTick (&mock_systick)
#define USART1 (&mock_usart1)
#define USART2 (&mock_usart2)
#define USART3 (&mock_usart3)
#define NVIC   (&mock_nvic)
#define TIM2   (&mock_tim2)
#define TIM3   (&mock_tim3)
#define TIM4   (&mock_tim4)
#define EXTI   (&mock_exti)
#define AFIO   (&mock_afio)
#define ADC1   (&mock_adc1)
#else
#define GPIOA ((GPIO_TypeDef *)0x40010800UL)
#define GPIOB ((GPIO_TypeDef *)0x40010C00UL)
#define GPIOC ((GPIO_TypeDef *)0x40011000UL)
#define RCC   ((RCC_TypeDef  *)0x40021000UL)
#define FLASH ((FLASH_TypeDef *)0x40022000UL)
#define SysTick ((SysTick_TypeDef *)0xE000E010UL)
#define USART1 ((USART_TypeDef *)0x40013800UL)
#define USART2 ((USART_TypeDef *)0x40004400UL)
#define USART3 ((USART_TypeDef *)0x40004800UL)
#define NVIC   ((NVIC_TypeDef  *)0xE000E100UL)
#define TIM2   ((TIM_TypeDef   *)0x40000000UL)
#define TIM3   ((TIM_TypeDef   *)0x40000400UL)
#define TIM4   ((TIM_TypeDef   *)0x40000800UL)
#define EXTI   ((EXTI_TypeDef  *)0x40010400UL)
#define AFIO   ((AFIO_TypeDef  *)0x40010000UL)
#define ADC1   ((ADC_TypeDef   *)0x40012400UL)
#endif

#include "spi_regs.h"
#include "i2c_regs.h"
#endif
