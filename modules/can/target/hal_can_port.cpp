#include "hal_can_port.hpp"

namespace pdb::target {

static_assert(kCanRx == Pin{Port::A, 11} && kCanTx == Pin{Port::A, 12}, "update begin()");

bool HalCanPort::begin() {
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_HSERDY) == 0) return false;
    RCC_PeriphCLKInitTypeDef clock{};
    clock.PeriphClockSelection = RCC_PERIPHCLK_FDCAN;
    clock.FdcanClockSelection = RCC_FDCANCLKSOURCE_HSE;
    if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return false;
    __HAL_RCC_FDCAN_CLK_ENABLE();

    GPIO_InitTypeDef pins{};
    pins.Pin = GPIO_PIN_11 | GPIO_PIN_12;
    pins.Mode = GPIO_MODE_AF_PP;
    pins.Pull = GPIO_NOPULL;
    pins.Speed = GPIO_SPEED_FREQ_MEDIUM;
    pins.Alternate = GPIO_AF9_FDCAN1;
    HAL_GPIO_Init(GPIOA, &pins);

    handle_.Instance = FDCAN1;
    handle_.Init.ClockDivider = FDCAN_CLOCK_DIV1;
    handle_.Init.FrameFormat = FDCAN_FRAME_CLASSIC;
    handle_.Init.Mode = FDCAN_MODE_NORMAL;
    handle_.Init.AutoRetransmission = ENABLE;
    handle_.Init.TransmitPause = DISABLE;
    handle_.Init.ProtocolException = DISABLE;
    // 20 MHz / (1 + 16 + 3) = 1 Mbit/s, sampling at 85%.
    handle_.Init.NominalPrescaler = 1;
    handle_.Init.NominalTimeSeg1 = 16;
    handle_.Init.NominalTimeSeg2 = 3;
    handle_.Init.NominalSyncJumpWidth = 3;
    handle_.Init.DataPrescaler = 1;  // unused in classic mode, but HAL checks them
    handle_.Init.DataTimeSeg1 = 16;
    handle_.Init.DataTimeSeg2 = 3;
    handle_.Init.DataSyncJumpWidth = 3;
    handle_.Init.StdFiltersNbr = 0;
    handle_.Init.ExtFiltersNbr = 0;
    handle_.Init.TxFifoQueueMode = FDCAN_TX_FIFO_OPERATION;
    if (HAL_FDCAN_Init(&handle_) != HAL_OK) return false;
    // DroneCAN only uses extended data frames.
    if (HAL_FDCAN_ConfigGlobalFilter(&handle_, FDCAN_REJECT, FDCAN_ACCEPT_IN_RX_FIFO0,
                                     FDCAN_REJECT_REMOTE, FDCAN_REJECT_REMOTE) != HAL_OK) {
        return false;
    }
    running_ = HAL_FDCAN_Start(&handle_) == HAL_OK;
    return running_;
}

// After too many errors (e.g. shorted wires) the controller stops itself. Restart it;
// hardware then waits for the bus to be quiet before joining again.
void HalCanPort::recoverFromBusOff() {
    if ((FDCAN1->PSR & FDCAN_PSR_BO) != 0) CLEAR_BIT(FDCAN1->CCCR, FDCAN_CCCR_INIT);
}

bool HalCanPort::send(const CanFrame& frame) {
    if (!running_) return false;
    recoverFromBusOff();
    if (HAL_FDCAN_GetTxFifoFreeLevel(&handle_) == 0) return false;
    FDCAN_TxHeaderTypeDef header{};
    header.Identifier = frame.id;
    header.IdType = FDCAN_EXTENDED_ID;
    header.TxFrameType = FDCAN_DATA_FRAME;
    header.DataLength = frame.length;  // FDCAN_DLC_BYTES_n equals n for 0-8 bytes
    header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    header.BitRateSwitch = FDCAN_BRS_OFF;
    header.FDFormat = FDCAN_CLASSIC_CAN;
    header.TxEventFifoControl = FDCAN_NO_TX_EVENTS;
    return HAL_FDCAN_AddMessageToTxFifoQ(&handle_, &header, frame.data.data()) == HAL_OK;
}
static_assert(FDCAN_DLC_BYTES_8 == 8 && FDCAN_DLC_BYTES_1 == 1, "DataLength needs converting");

bool HalCanPort::receive(CanFrame& frame) {
    if (!running_ || HAL_FDCAN_GetRxFifoFillLevel(&handle_, FDCAN_RX_FIFO0) == 0) return false;
    FDCAN_RxHeaderTypeDef header{};
    std::uint8_t data[64] = {};  // HAL may write up to a full CAN FD frame
    if (HAL_FDCAN_GetRxMessage(&handle_, FDCAN_RX_FIFO0, &header, data) != HAL_OK) return false;
    frame.id = header.Identifier;
    frame.length = static_cast<std::uint8_t>(header.DataLength > 8 ? 8 : header.DataLength);
    for (std::size_t i = 0; i < frame.length; ++i) frame.data[i] = data[i];
    return true;
}

DroneCanNode::UniqueId readUniqueId() {
    DroneCanNode::UniqueId id{};
    const std::uint32_t words[3] = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()};
    for (std::size_t i = 0; i < 12; ++i) {
        id[i] = static_cast<std::uint8_t>(words[i / 4] >> (8 * (i % 4)));
    }
    return id;
}

}  // namespace pdb::target
