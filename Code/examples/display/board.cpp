#include "board.hpp"
#include "stm32f4xx_ll_adc.h"
#include "stm32f4xx_ll_bus.h"
#include "stm32f4xx_ll_dma.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_rcc.h"
#include "stm32f4xx_ll_tim.h"

// Acquisition path: TIM2 update -> ADC1 conversion on PA0 -> DMA2 write to RAM.
// The CPU polls for the result of the whole block. SysTick supplies the timeout clock.
namespace {
// Written by the interrupt handler and read by foreground code. Volatile makes
// polling read the current value each time, even when main never writes it.
volatile uint32_t ticks = 0;
constexpr auto stream = LL_DMA_STREAM_0;
auto* const adcDma = DMA2;
// TIM2 uses an integer divider, so the requested rate must divide its clock exactly.
static_assert(board::coreHz % board::sampleHz == 0);
}

// The startup vector table looks up this symbol by its unmangled name.
extern "C" void SysTick_Handler() {
    ticks = ticks + 1;
}

void board::init() {
    // Select the nominal 16 MHz internal RC clock. With all bus prescalers at 1,
    // HCLK, PCLK1, PCLK2 and the TIM2 clock all run at the same nominal rate.
    LL_RCC_HSI_Enable();
    while (!LL_RCC_HSI_IsReady()) {}
    LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_HSI);
    while (LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_HSI) {}
    LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
    LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_1);
    LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_1);
    SystemCoreClock = coreHz;
    // Reload SysTick every 16,000 core cycles. Its interrupt increments ticks once
    // per millisecond, including while the foreground waits for DMA or SPI.
    SysTick_Config(coreHz / 1'000);
    __enable_irq();

    // RCC gates each peripheral's register clock. Turn it on before configuring it.
    LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA | LL_AHB1_GRP1_PERIPH_DMA2);
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_TIM2);
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_ADC1);

    // PA0 is ADC1 channel 0. The external divider sets the pin voltage, so leave
    // the GPIO pulls off and select analog mode to disable the digital input buffer.
    LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_0, LL_GPIO_MODE_ANALOG);
    LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_0, LL_GPIO_PULL_NO);

    // PSC=0 divides by 1. The counter runs from 0 through ARR=159, so one update
    // takes 160 clocks at 16 MHz (10 us). Force an update to load the settings,
    // then route future updates to TRGO, the timer's internal trigger output.
    LL_TIM_SetPrescaler(TIM2, 0);
    LL_TIM_SetAutoReload(TIM2, coreHz / sampleHz - 1);
    LL_TIM_GenerateEvent_UPDATE(TIM2);
    LL_TIM_SetTriggerOutput(TIM2, LL_TIM_TRGO_UPDATE);

    // APB2 / 2 gives an 8 MHz ADC clock. Sampling takes 56 cycles to let the
    // internal sampling capacitor settle. The 12-bit conversion adds 12 cycles,
    // for about 8.5 us total within the 10 us trigger interval.
    LL_ADC_SetCommonClock(__LL_ADC_COMMON_INSTANCE(ADC1), LL_ADC_CLOCK_SYNC_PCLK_DIV2);
    LL_ADC_SetResolution(ADC1, LL_ADC_RESOLUTION_12B);
    LL_ADC_SetChannelSamplingTime(ADC1, LL_ADC_CHANNEL_0, LL_ADC_SAMPLINGTIME_56CYCLES);
    // The regular sequence contains just one rank (slot), assigned to channel 0.
    // Single mode waits for another trigger after each conversion.
    LL_ADC_REG_SetSequencerLength(ADC1, LL_ADC_REG_SEQ_SCAN_DISABLE);
    LL_ADC_REG_SetSequencerRanks(ADC1, LL_ADC_REG_RANK_1, LL_ADC_CHANNEL_0);
    LL_ADC_REG_SetContinuousMode(ADC1, LL_ADC_REG_CONV_SINGLE);

    // ADC1 requests are routed to DMA2 stream 0, channel 0. The source stays at
    // the ADC data register and the destination advances one uint16_t per sample.
    // Normal mode ends after the requested count. Direct mode bypasses the FIFO.
    LL_DMA_SetChannelSelection(adcDma, stream, LL_DMA_CHANNEL_0);
    LL_DMA_ConfigTransfer(adcDma, stream, LL_DMA_DIRECTION_PERIPH_TO_MEMORY |
        LL_DMA_MODE_NORMAL | LL_DMA_PERIPH_NOINCREMENT | LL_DMA_MEMORY_INCREMENT |
        LL_DMA_PDATAALIGN_HALFWORD | LL_DMA_MDATAALIGN_HALFWORD | LL_DMA_PRIORITY_HIGH);
    LL_DMA_DisableFifoMode(adcDma, stream);
}

uint32_t board::millis() {
    return ticks;
}

void board::delay(uint32_t ms) {
    const auto start = millis();
    // Subtract unsigned tick counts so a single wrap still gives elapsed time.
    // Waiting past ms ticks accounts for starting partway through a tick.
    while (millis() - start <= ms) {}
}

bool board::capture(uint16_t* samples, unsigned count) {
    // Clear status left by a previous capture, then arm DMA before any ADC result
    // can arrive. Otherwise a stale completion flag could end this wait early.
    LL_DMA_ClearFlag_TC0(adcDma); // Сбрасываем отметку: Передача всего блока завершилась.
    LL_DMA_ClearFlag_HT0(adcDma); // Сбрасываем отметку: DMA передал половину блока.
    LL_DMA_ClearFlag_TE0(adcDma); // Сбрасываем отметку: Возникла ошибка передачи DMA.
    LL_DMA_ClearFlag_DME0(adcDma); // Сбрасываем отметку: Возникла ошибка DMA в прямом режиме.
    LL_DMA_ClearFlag_FE0(adcDma); // Сбрасываем отметку: Возникла ошибка буфера FIFO потока DMA.
    LL_ADC_ClearFlag_OVR(ADC1); // Сбрасываем отметку: новый результат появился до чтения предыдущего.
    LL_ADC_ClearFlag_EOCS(ADC1); // Сбрасываем отметку: АЦП закончил преобразование.
    LL_DMA_ConfigAddresses(adcDma, stream, // Настраиваем адреса для потока 0 контроллера DMA2.
        LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA), // Источник — адрес регистра результата ADC1.
        reinterpret_cast<uintptr_t>(samples), // Приёмник — адрес первого элемента массива в памяти.
        LL_DMA_DIRECTION_PERIPH_TO_MEMORY); // Направление передачи — от периферии в память.
    LL_DMA_SetDataLength(adcDma, stream, count); // Сколько отсчётов записать в массив.
    LL_DMA_EnableStream(adcDma, stream);

    // Keep ADC DMA requests enabled across the one-conversion sequences. DMA's
    // own transfer counter still limits how many samples can be written to RAM.
    // После каждого готового измерения АЦП посылает запрос DMA.
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
    LL_ADC_REG_SetTriggerSource(ADC1, LL_ADC_REG_TRIG_EXT_TIM2_TRGO);
    LL_ADC_Enable(ADC1); // Включаем АЦП перед первым измерением.
    delay(1); // ADC startup time before applying the first trigger.
    // Arm the ADC for the rising edge of the internal TIM2 trigger signal.
    LL_ADC_REG_StartConversionExtTrig(ADC1, LL_ADC_REG_TRIG_EXT_RISING); // Запуск измерения по переходу сигнала таймера из 0 в 1.

    // Start the timer last, with both ADC and DMA ready. A 16,000-sample block
    // takes about 160 ms. The timeout adds 20 ms of margin.
    LL_TIM_SetCounter(TIM2, 0);
    const auto start = millis();
    const auto timeout = count * 1'000 / sampleHz + 20;
    LL_TIM_EnableCounter(TIM2); // Запускаем счётчик таймера TIM2.
    // Poll for transfer completion (TC), a DMA transfer or direct-mode error
    // (TE/DME), an ADC overrun (OVR), or expiry of the timeout.
    while (!LL_DMA_IsActiveFlag_TC0(adcDma) &&
           !LL_DMA_IsActiveFlag_TE0(adcDma) &&
           !LL_DMA_IsActiveFlag_DME0(adcDma) &&
           !LL_ADC_IsActiveFlag_OVR(ADC1) &&
           millis() - start < timeout) {}

    // Stop producing samples before shutting down the receiver. The same cleanup
    // runs on failure, so the next call can reconfigure a disabled DMA stream.
    LL_TIM_DisableCounter(TIM2);
    LL_ADC_REG_StopConversionExtTrig(ADC1);
    LL_ADC_Disable(ADC1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_NONE);
    // Accept the block if DMA reports the full count without either DMA error.
    const bool complete = LL_DMA_IsActiveFlag_TC0(adcDma) &&
        !LL_DMA_IsActiveFlag_TE0(adcDma) && !LL_DMA_IsActiveFlag_DME0(adcDma);
    LL_DMA_DisableStream(adcDma, stream);
    while (LL_DMA_IsEnabledStream(adcDma, stream)) {}
    // Order memory accesses before the caller reads the completed buffer.
    // This STM32 has no data cache to invalidate for the SRAM buffer.
    __DMB();
    return complete;
}
