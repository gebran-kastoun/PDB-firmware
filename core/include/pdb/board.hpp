// Board map for PDB_2P1_PEKKA (PCB-00055), taken from the Altium netlist.
// This is the only place pin numbers, I2C addresses and shunt values live.
#pragma once
#include <array>
#include <cstdint>

namespace pdb {

enum class Port : std::uint8_t { A, B, C };

struct Pin {
    Port port;
    std::uint8_t number;
    constexpr bool operator==(const Pin& o) const { return port == o.port && number == o.number; }
};

// ---- Switchable output channels ------------------------------------------
// OFF is active HIGH: high turns the channel off. A 10k pull-down keeps every
// channel ON while the MCU is in reset.
enum class StatusKind : std::uint8_t {
    PowerGood,  // high = output good
    FaultN,     // low = eFuse fault
};

struct Channel {
    const char* name;
    Pin off;
    Pin status;
    StatusKind statusKind;
};

inline constexpr std::array<Channel, 7> kChannels{{
    {"CH1_PIX1", {Port::B, 9}, {Port::C, 13}, StatusKind::PowerGood},
    {"CH2_PIX2", {Port::A, 4}, {Port::C, 15}, StatusKind::PowerGood},
    {"CH3_AUX", {Port::A, 0}, {Port::B, 7}, StatusKind::PowerGood},
    {"CH4_SERVO", {Port::B, 5}, {Port::C, 11}, StatusKind::PowerGood},
    {"CH5_TILT", {Port::B, 6}, {Port::B, 4}, StatusKind::PowerGood},
    {"CH6_AIRDROP", {Port::C, 4}, {Port::A, 1}, StatusKind::PowerGood},
    {"CH7_POE", {Port::A, 10}, {Port::B, 11}, StatusKind::FaultN},
}};

// The 3V3 rail powers the MCU and cannot be switched off.
inline constexpr Pin kLogic3v3PowerGood{Port::A, 6};

// ---- INA226 monitors -----------------------------------------------------
enum class Strap : std::uint8_t { Gnd = 0, Vs = 1, Sda = 2, Scl = 3 };

constexpr std::uint8_t ina226Address(Strap a1, Strap a0) {
    return static_cast<std::uint8_t>(0x40u | (static_cast<unsigned>(a1) << 2) |
                                     static_cast<unsigned>(a0));
}

struct Monitor {
    const char* name;
    std::uint8_t address;  // 7-bit
    std::uint16_t shuntMicroOhm;
    std::uint16_t nominalMilliVolt;
    Pin alert;  // active low, open drain; some lines are shared, see below
};

inline constexpr Pin kAlertCh1Ch3{Port::B, 0};  // CH3 is tied to CH1 by R914
inline constexpr Pin kAlertCh2Ch4{Port::B, 1};  // CH4 is tied to CH2 by R915
inline constexpr Pin kAlertCh5{Port::A, 5};     // both CH5 monitors
inline constexpr Pin kAlertCh6{Port::A, 7};
inline constexpr Pin kAlertCh7{Port::B, 10};
inline constexpr Pin kAlert3v3{Port::B, 2};
inline constexpr Pin kAlertVin{Port::C, 14};

inline constexpr std::array<Pin, 7> kAlertLines{
    {kAlertCh1Ch3, kAlertCh2Ch4, kAlertCh5, kAlertCh6, kAlertCh7, kAlert3v3, kAlertVin}};

inline constexpr std::array<Monitor, 10> kMonitors{{
    {"CH1_PIX1", ina226Address(Strap::Gnd, Strap::Gnd), 10000, 5200, kAlertCh1Ch3},
    {"CH2_PIX2", ina226Address(Strap::Gnd, Strap::Vs), 10000, 5200, kAlertCh2Ch4},
    {"CH3_AUX", ina226Address(Strap::Gnd, Strap::Sda), 2000, 5200, kAlertCh1Ch3},
    {"CH4_SERVO", ina226Address(Strap::Gnd, Strap::Scl), 2000, 7300, kAlertCh2Ch4},
    {"CH5_TILT", ina226Address(Strap::Vs, Strap::Gnd), 2000, 8300, kAlertCh5},
    {"CH5_TILT_R", ina226Address(Strap::Sda, Strap::Vs), 2000, 8300, kAlertCh5},
    {"CH6_AIRDROP", ina226Address(Strap::Vs, Strap::Vs), 10000, 12000, kAlertCh6},
    {"CH7_POE", ina226Address(Strap::Vs, Strap::Sda), 20000, 24000, kAlertCh7},
    {"LOGIC_3V3", ina226Address(Strap::Vs, Strap::Scl), 20000, 3300, kAlert3v3},
    {"VIN_24V", ina226Address(Strap::Sda, Strap::Gnd), 2000, 24000, kAlertVin},
}};

// ---- Everything else -----------------------------------------------------
inline constexpr Pin kHeartbeatN{Port::C, 10};  // D1019, active low

inline constexpr Pin kUartTx{Port::A, 2};  // USART2, J1003
inline constexpr Pin kUartRx{Port::A, 3};
inline constexpr Pin kI2cSda{Port::A, 8};  // I2C2
inline constexpr Pin kI2cScl{Port::A, 9};
inline constexpr Pin kCanRx{Port::A, 11};  // FDCAN1
inline constexpr Pin kCanTx{Port::A, 12};
inline constexpr Pin kSdCs{Port::B, 12};  // SPI2
inline constexpr Pin kSdSck{Port::B, 13};
inline constexpr Pin kSdMiso{Port::B, 14};
inline constexpr Pin kSdMosi{Port::B, 15};
inline constexpr Pin kSdCardDetect{Port::C, 6};

// Never configure these: debug port and BOOT0.
inline constexpr std::array<Pin, 5> kReservedPins{{
    {Port::A, 13},  // SWDIO
    {Port::A, 14},  // SWCLK
    {Port::A, 15},  // SWDEXTB
    {Port::B, 3},   // SWO
    {Port::B, 8},   // BOOT0 / SW901
}};

}  // namespace pdb
