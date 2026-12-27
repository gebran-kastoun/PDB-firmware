#include "system.hpp"

#include "pdb/boot.hpp"
#include "stm32g4xx_hal.h"

namespace pdb::target {
namespace {

bool startPll(bool useCrystal) {
    RCC_OscInitTypeDef osc{};
    osc.PLL.PLLState = RCC_PLL_ON;
    if (useCrystal) {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        osc.HSEState = RCC_HSE_ON;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        osc.PLL.PLLM = RCC_PLLM_DIV2;  // 20 MHz / 2 = 10 MHz
        osc.PLL.PLLN = 34;             // x34 = 340 MHz
    } else {
        osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        osc.HSIState = RCC_HSI_ON;
        osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        osc.PLL.PLLM = RCC_PLLM_DIV4;  // 16 MHz / 4 = 4 MHz
        osc.PLL.PLLN = 85;             // x85 = 340 MHz
    }
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = RCC_PLLQ_DIV2;
    osc.PLL.PLLR = RCC_PLLR_DIV2;  // 170 MHz system clock
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) return false;

    RCC_ClkInitTypeDef clk{};
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 |
                    RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    return HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_4) == HAL_OK;
}

}  // namespace

ClockSource startBoard(HalGpio& gpio) {
    applySafeBootState(gpio);

    HAL_Init();
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    __HAL_RCC_PWR_CLK_ENABLE();
    // PB4 (CH5 power good) and PB6 (CH5 OFF) double as USB-C CC pins. Turn off
    // their built-in pull-downs, which would fight the 100k power-good pull-up.
    HAL_PWREx_DisableUCPDDeadBattery();

    // Boost mode is required above 150 MHz.
    if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST) != HAL_OK) {
        return ClockSource::Failed;
    }
    if (startPll(true)) return ClockSource::Crystal;
    if (startPll(false)) return ClockSource::Internal;
    return ClockSource::Failed;
}

}  // namespace pdb::target

extern "C" void SysTick_Handler() { HAL_IncTick(); }

// The ST startup file replaces the C library's own (-nostartfiles), which expects these.
extern "C" void _init() {}
extern "C" void _fini() {}
