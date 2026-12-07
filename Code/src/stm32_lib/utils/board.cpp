#include <stm32_lib/utils/board.hpp>

#include <stdint.h>
#include <stm32_lib/utils/ports.hpp>

#include <stm32f4xx_ll_pwr.h>
#include <stm32f4xx_ll_rcc.h>
#include <stm32f4xx_ll_system.h>
#include <stm32f4xx_ll_bus.h>
#include <stm32f4xx_ll_adc.h>



// ReSharper disable once CppUseInternalLinkage
volatile uint32_t ticks = 0;
extern "C" void SysTick_Handler() {
    ticks = ticks + 1;
}

namespace {
    void initPll80MHz() {
        // Enable internal 16MHz clock for PLL
        LL_RCC_HSI_Enable();
        while (LL_RCC_HSI_IsReady() != 1) {}

        LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);
        LL_PWR_SetRegulVoltageScaling(LL_PWR_REGU_VOLTAGE_SCALE2);

        LL_FLASH_SetLatency(LL_FLASH_LATENCY_4);
        while (LL_FLASH_GetLatency() != LL_FLASH_LATENCY_4) {}

        // Set up 80MHz
        LL_RCC_PLL_ConfigDomain_SYS(
            LL_RCC_PLLSOURCE_HSI,
            LL_RCC_PLLM_DIV_10,
            200,
            LL_RCC_PLLP_DIV_4
        );

        MODIFY_REG(RCC->PLLCFGR, RCC_PLLCFGR_PLLQ, LL_RCC_PLLQ_DIV_8);

        LL_RCC_PLL_Enable();
        while (LL_RCC_PLL_IsReady() != 1) {}
        while (LL_PWR_IsActiveFlag_VOS() != 1) {}

        LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
        LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_4);
        LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_2);

        LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);
        while (LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL) {}
    }

    void initADC() {
        LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_ADC1);
        LL_ADC_SetCommonClock(__LL_ADC_COMMON_INSTANCE(ADC1), LL_ADC_CLOCK_SYNC_PCLK_DIV2);

        LL_ADC_SetResolution(ADC1, LL_ADC_RESOLUTION_12B);
        LL_ADC_SetDataAlignment(ADC1, LL_ADC_DATA_ALIGN_RIGHT);
        LL_ADC_SetSequencersScanMode(ADC1, LL_ADC_SEQ_SCAN_DISABLE);

        LL_ADC_REG_SetSequencerLength(ADC1, LL_ADC_SEQ_SCAN_DISABLE);
        LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, LL_ADC_CHANNEL_0);
        LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_0, LL_ADC_SAMPLINGTIME_84CYCLES);

        LL_ADC_REG_SetTriggerSource(ADC1, LL_ADC_REG_TRIG_SOFTWARE);
        LL_ADC_REG_SetContinuousMode(ADC1, LL_ADC_REG_CONV_SINGLE);
        LL_ADC_REG_SetSequencerDiscont(ADC1, LL_ADC_REG_SEQ_DISCONT_DISABLE);
        LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_NONE);
        LL_ADC_REG_SetFlagEndOfConversion(ADC1, LL_ADC_REG_FLAG_EOC_UNITARY_CONV);

        utils::IOPin input_pin = {.port = utils::PORT::A, .port_number = 0};
        utils::setPinMode(input_pin, utils::PINMODE::ANALOG_NO_PULL);

        LL_ADC_Enable(ADC1);
        utils::board::delay(1);
    }
}

void utils::board::init() {
    initPll80MHz();

    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000);

    // Enable IRQ
    __enable_irq();

    // Enable clocks for periphery
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA | LL_AHB1_GRP1_PERIPH_DMA2);
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM2);

    initADC();
}

uint32_t utils::board::millis() {
    return ticks;
}

void utils::board::delay(const uint32_t ms) {
    const uint32_t start = millis();
    while (millis() - start < ms);
}

uint16_t utils::board::readAdc1() {
    LL_ADC_REG_StartConversionSWStart(ADC1);
    while (!LL_ADC_IsActiveFlag_EOCS(ADC1)) {}

    return LL_ADC_REG_ReadConversionData12(ADC1);
}
