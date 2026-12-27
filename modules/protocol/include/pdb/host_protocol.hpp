// Text protocol between the board and the testing UI. Full description: PROTOCOL.md
#pragma once
#include "pdb/serial.hpp"
#include "pdb/telemetry.hpp"

namespace pdb {

// What the host can ask the board to do. The app connects this to the real modules.
class IHostCommands {
public:
    enum class Result { Ok, BadChannel, NeedsForce, Unavailable };
    virtual Result setChannel(std::size_t channel, bool on, bool force) = 0;  // 0 = CH1
    virtual Result clearWarnings() = 0;

protected:
    ~IHostCommands() = default;
};

class HostProtocol {
public:
    static constexpr std::size_t kMaxCommand = 48;
    static constexpr std::uint32_t kMinStreamMs = 50;
    static constexpr std::uint32_t kMaxStreamMs = 60000;

    HostProtocol(ISerial& serial, IHostCommands& commands) : serial_(serial), commands_(commands) {}

    // Call every loop: handles received commands and sends telemetry when due.
    void update(std::uint32_t nowMs, const Snapshot& snapshot);

private:
    void handleLine(const Snapshot& snapshot);
    void sendTelemetry(const Snapshot& snapshot);
    void reply(IHostCommands::Result result);
    void sendOk();
    void sendError(const char* code);
    template <typename Line>
    void finish(Line& line);

    ISerial& serial_;
    IHostCommands& commands_;
    char line_[kMaxCommand + 1] = {};
    std::size_t length_ = 0;
    bool tooLong_ = false;
    std::uint32_t streamMs_ = 0;  // 0 = off
    std::uint32_t lastSentMs_ = 0;
    std::uint32_t nowMs_ = 0;
};

}  // namespace pdb
