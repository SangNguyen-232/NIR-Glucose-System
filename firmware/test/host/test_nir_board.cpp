// Prefer the local mocks even when IntelliSense uses the ESP32 include paths.
#include "Arduino.h"
#include "Wire.h"
#include "app/acquisition.h"
#include "app/commands.h"
#include "app/led_controller.h"
#include "drivers/ads1115.h"
#include "hal/leds.h"
#include "protocol/serial_command_buffer.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <initializer_list>

#ifdef NDEBUG
#error "The host test requires assertions."
#endif

// Only J2 is wired. Any attempt to drive J3 (D8/D7) must fail this test.
static_assert(sizeof(nir::ledPins) / sizeof(nir::ledPins[0]) == 2, "Expected two J2 signals");
static bool enabled[2], high[2];
static bool ambientEnabled;
static bool testingLeds, stuckHigh;
static unsigned ledEdges;
static uint32_t now;
static unsigned conversions, polls;
static bool optOnly;
static bool measuringOpt;
static bool diagnosing;
static unsigned groupSize = 1;
static unsigned failAt = UINT32_MAX;
static unsigned optPulses;
static uint8_t stuckBusPin;
static int16_t optRaw;
enum class Fault {
    none,
    noAdc,
    wrongTmp,
    wrongTsl,
    tmpReset,
    tslInvalid,
    darkRead,
    firstLed,
    shortRead,
    busy,
    adcReset,
    ledLost
};
static Fault fault;

// Model the bench wiring independently of ledPins so a channel swap is observable.
static constexpr uint8_t j2Pins[] = {18, 21}; // J8/R1, J9/R2

static unsigned channel(uint8_t pin)
{
    for (unsigned i = 0; i < 2; ++i)
        if (j2Pins[i] == pin) return i;
    assert(false);
    return 0;
}

static unsigned light()
{
    for (unsigned i = 0; i < 2; ++i)
        if (!high[i]) return i + 1;
    return 0;
}

void pinMode(uint8_t pin, uint8_t mode)
{
    assert(mode == OUTPUT && high[channel(pin)]); // Preload HIGH before enabling output.
    enabled[channel(pin)] = true;
}

void digitalWrite(uint8_t pin, uint8_t value)
{
    assert(!optOnly); // Reading J4 must never drive either LED.
    const unsigned i = channel(pin);
    if (value == LOW) assert(enabled[i] && light() == 0);
    if (measuringOpt && value == LOW) {
        assert(i == optPulses && conversions == (i + 1) * groupSize);
        ++optPulses;
    }
    if (testingLeds && high[i] != (value == HIGH)) ++ledEdges;
    high[i] = value == HIGH;
}

int digitalRead(uint8_t pin)
{
    if (pin == 11 || pin == 12) return pin == stuckBusPin ? LOW : HIGH;
    return high[channel(pin)] || stuckHigh ? HIGH : LOW;
}

uint32_t millis()
{
    return now;
}
void delay(uint32_t ms)
{
    assert(!testingLeds);
    now += ms;
}

TwoWire Wire;
static uint8_t addr, tx[3], rx[2];
static size_t sent, pos, received;
static uint16_t config;
static bool converting;
static bool inspectingRegisters;
static unsigned registerReads;
static uint16_t thresholdLow = 0x8000, thresholdHigh = 0x7FFF;

bool TwoWire::begin(int sda, int scl, uint32_t hz)
{
    assert(!testingLeds);
    assert(sda == 11 && scl == 12 && hz == 100000);
    assert(enabled[0] && enabled[1] && light() == 0);
    return true;
}
void TwoWire::setTimeOut(uint16_t ms)
{
    assert(ms > 0);
}
void TwoWire::beginTransmission(uint8_t address)
{
    assert(!testingLeds);
    if (optOnly || measuringOpt) assert(address == 0x49);
    addr = address;
    sent = 0;
}
size_t TwoWire::write(uint8_t byte)
{
    assert(sent < sizeof(tx));
    tx[sent++] = byte;
    return 1;
}
uint8_t TwoWire::endTransmission(bool stop)
{
    assert(addr == 0x49 || addr == 0x48 || addr == 0x29);
    if (addr != 0x49) assert(light() == 0);
    if (addr == 0x49 && fault == Fault::noAdc) return 2;
    if (inspectingRegisters) {
        assert(addr == 0x49 && sent <= 1); // Only ACK probes and pointer selection.
        if (sent == 1) {
            constexpr uint8_t pointers[] = {1, 2, 3, 1, 1};
            assert(registerReads < sizeof(pointers) && tx[0] == pointers[registerReads]);
            assert(stop == (registerReads == 4));
            ++registerReads;
        }
    } else if (sent == 1)
        assert(!stop);
    if (sent == 2 && addr == 0x29) {
        assert(stop && (tx[0] == 0xA0 || (tx[0] == 0xA1 && tx[1] == 0)));
        if (tx[0] == 0xA0) ambientEnabled = tx[1] == 3;
    }
    if (sent == 3 && addr == 0x49) {
        assert(!ambientEnabled && stop && tx[0] == 1);
        config = (tx[1] << 8) | tx[2];
        polls = 0;
        converting = true;
        if (diagnosing) {
            assert(light() == 0 && conversions < 102);
            // A0 for the noise test, then A2/GND and A3/GND. Never use J11.
            assert(config == (conversions < 100 ? 0xC383 : conversions == 100 ? 0xE383 : 0xF383));
        } else if (optOnly || measuringOpt) {
            assert(config == 0xC383); // AIN0/GND, ±4.096 V, single-shot, 128 SPS
        } else {
            assert(light() == conversions / 2);
            assert(config == (conversions % 2 ? 0xD583 : 0xC583));
        }
    }
    return 0;
}

size_t TwoWire::requestFrom(uint8_t address, size_t count)
{
    assert(address == addr && sent == 1 && count <= sizeof(rx));
    if (!optOnly) assert(now < 10000);
    pos = 0;
    uint16_t value = 0;
    const uint8_t reg = tx[0];
    if (addr == 0x29) { // TSL2591 uses little-endian channel registers.
        assert(reg == 0xB2 || ambientEnabled);
        assert(count == (reg < 0xB4 ? 1u : 2u));
        switch (reg) {
            case 0xB2: value = fault == Fault::wrongTsl ? 0 : 0x50; break;
            case 0xB3: value = fault == Fault::tslInvalid ? 0 : 1; break;
            case 0xB4: value = 0x1234; break;
            case 0xB6: value = 0x5678; break;
            default: assert(false);
        }
        rx[0] = value & 255;
        rx[1] = value >> 8;
    } else {
        assert(count == 2);
        if (addr == 0x48) {
            assert(reg == 0x0F || reg == 0);
            if (reg == 0)
                value = fault == Fault::tmpReset ? 0x8000 : 0xFF40;
            else
                value = fault == Fault::wrongTmp ? 0 : 0x0117;
        } else if (reg == 2) {
            if (fault == Fault::shortRead) return received = 1;
            value = thresholdLow;
        } else if (reg == 3) {
            value = thresholdHigh;
        } else if (reg == 1 && !converting) {
            value = config; // The reset value has OS=1 until the first start.
        } else if (reg == 1) {
            ++polls;
            assert(polls <= 100);
            converting = polls == 1 || (light() == 2 && fault == Fault::busy);
            value = converting ? config & 0x7FFF : config;
            if (light() == 2 && fault == Fault::adcReset) value = 0x8583;
        } else {
            assert(reg == 0 && !converting && polls >= 2);
            if (measuringOpt)
                assert(light() == conversions / groupSize);
            else if (!optOnly)
                assert(light() == conversions / 2);
            if (conversions == failAt || (light() == 0 && fault == Fault::darkRead) ||
                (light() == 1 && fault == Fault::firstLed) || (light() == 2 && fault == Fault::shortRead))
                return received = 1;
            if (diagnosing) {
                if (conversions < 100)
                    value = optRaw + (conversions % 2);
                else
                    value = conversions == 100 ? 0xFFFF : 2;
            } else if (measuringOpt && groupSize == 8) {
                const int16_t base[] = {64, 15999, -2};
                value = base[light()] + (conversions % 8 == 7 ? 2 : 0);
                if (fault == Fault::ledLost && conversions == 10) stuckHigh = true;
            } else if (measuringOpt) {
                const int16_t samples[] = {64, 10960, 32}; // LED2 below background
                assert(conversions < 3);
                value = samples[conversions];
            } else {
                value = optOnly ? optRaw : (conversions == 0 ? 0xFFFE : 1000 + conversions);
                if (fault == Fault::ledLost && conversions == 2) stuckHigh = true;
            }
            ++conversions;
        }
        rx[0] = value >> 8;
        rx[1] = value & 255;
    }
    return received = count;
}
int TwoWire::read()
{
    assert(pos < received);
    return rx[pos++];
}

static void checkOff()
{
    assert(nir::activeLedPhase() == 0);
    const auto outputs = nir::hal::readLedOutputs();
    assert(!outputs.led1On && !outputs.led2On && outputs.allOff());
    assert(light() == 0 && nir::hal::ledsOff() && nir::activeLedPin() == -1);
}

static void checkSequence(uint32_t start)
{
    using nir::LedState;
    static_assert(nir::ledOnMs == 30000, "Expected 30 seconds per LED");
    constexpr unsigned steps = 150000; // Over 52 days, including a millis() rollover.
    now = start;
    ledEdges = 0;
    assert(nir::startLedTest() == LedState::Running);
    for (unsigned step = 0; step < steps; ++step) {
        assert(nir::activeLedPhase() == step + 1);
        const unsigned i = step % nir::ledCount;
        const auto outputs = nir::hal::readLedOutputs();
        assert(outputs.led1On == (i == 0) && outputs.led2On == (i == 1));
        assert(light() == i + 1 && nir::activeLedPin() == j2Pins[i]);
        assert(!nir::hal::ledsOff());
        now += 29999;
        // Repeated commands must not restart the timer or toggle an output.
        assert(nir::startLedTest() == LedState::Running);
        assert(nir::updateLedTest() == LedState::Running);
        assert(nir::activeLedPhase() == step + 1);
        assert(light() == i + 1 && ledEdges == 2 * step + 1);
        ++now;
        assert(nir::updateLedTest() == LedState::Running);
    }
    assert(nir::activeLedPhase() == steps + 1 && light() == 1);
    assert(ledEdges == 2 * steps + 1);
    assert(nir::stopLedTest() == LedState::Stopped);
    checkOff();
    now += 30000;
    assert(nir::updateLedTest() == LedState::Stopped);
    checkOff();
}

static void checkLedTest()
{
    using nir::LedState;
    testingLeds = true;
    assert(nir::updateLedTest() == LedState::Idle);
    checkOff();
    high[1] = false; // GPIO readback must also be checked before the first Start.
    assert(nir::updateLedTest() == LedState::Fault);
    checkOff();
    checkSequence(0);
    checkSequence(UINT32_MAX - 10000); // millis() wraps during the first interval.

    assert(nir::startLedTest() == LedState::Running);
    now += 123;
    nir::Frame unused{};
    const char *error = nir::capture(unused);
    assert(error && std::strcmp(error, "led_test_busy") == 0);
    assert(light() == 1);
    assert(nir::stopLedTest() == LedState::Stopped);
    checkOff();
    now += 30000;
    assert(nir::updateLedTest() == LedState::Stopped);
    checkOff();
    high[0] = false;
    assert(nir::updateLedTest() == LedState::Fault);
    checkOff();

    assert(nir::startLedTest() == LedState::Running);
    ++now;
    stuckHigh = true;
    assert(nir::hal::readLedOutputs().allOff()); // Readback differs from the requested phase.
    assert(nir::updateLedTest() == LedState::Fault);
    stuckHigh = false;
    now += 30000;
    assert(nir::updateLedTest() == LedState::Fault);
    checkOff();
    testingLeds = false;
    now = 0;
}

static void checkOpt101()
{
    using nir::LedState;
    config = 0x8583; // ADS1115 power-up state.
    const auto sample = [](int16_t raw, double expectedV) {
        optOnly = true;
        optRaw = raw;
        nir::Opt101Reading reading{};
        const unsigned before = conversions;
        assert(nir::readOpt101(reading) == nullptr);
        assert(conversions == before + 1 && reading.raw == raw);
        assert(reading.volts() > expectedV - 1e-9 && reading.volts() < expectedV + 1e-9);
        optOnly = false;
    };
    assert(!nir::takeOpt101Slot());
    sample(64, 0.008);
    sample(-2, -0.00025);
    checkOff();
    now = UINT32_MAX - 500;
    assert(nir::startLedTest() == LedState::Running);
    const uint32_t started = now;
    assert(!nir::takeOpt101Slot());
    now += 20;
    assert(nir::takeOpt101Slot());
    sample(10960, 1.37);
    assert(light() == 1 && nir::activeLedPhase() == 1);
    for (unsigned i = 1; i < 30; ++i) {
        now = started + i * 1000 + 19;
        assert(!nir::takeOpt101Slot());
        ++now;
        assert(nir::takeOpt101Slot() && !nir::takeOpt101Slot());
    }
    now = started + 29999;
    assert(!nir::takeOpt101Slot());
    now = started + 30000;
    assert(nir::updateLedTest() == LedState::Running);
    assert(!nir::takeOpt101Slot());
    now += 20;
    assert(nir::takeOpt101Slot());
    sample(16800, 2.1);
    assert(light() == 2 && nir::activeLedPhase() == 2);
    now = started + 31019;
    assert(!nir::takeOpt101Slot());
    ++now;
    assert(nir::takeOpt101Slot());
    optOnly = true;
    config = 0x0220; // Unexpected device at 0x49, do not start a conversion.
    nir::Opt101Reading invalid{};
    const char *err = nir::readOpt101(invalid);
    assert(err && std::strcmp(err, "ads1115_config") == 0 && config == 0x0220);
    config = 0x4383; // A previous A0 conversion is still in progress (OS=0).
    err = nir::readOpt101(invalid);
    assert(err && std::strcmp(err, "ads1115_busy") == 0 && config == 0x4383);
    config = 0xC283; // Unexpected continuous mode.
    err = nir::readOpt101(invalid);
    assert(err && std::strcmp(err, "ads1115_config") == 0 && config == 0xC283);
    config = 0x8583;
    stuckBusPin = 12;
    err = nir::readOpt101(invalid);
    assert(err && std::strcmp(err, "i2c_scl_low") == 0);
    stuckBusPin = 11;
    err = nir::readOpt101(invalid);
    assert(err && std::strcmp(err, "i2c_sda_low") == 0);
    stuckBusPin = 0;
    const Fault failures[] = {Fault::noAdc, Fault::shortRead, Fault::busy, Fault::adcReset};
    for (Fault failure : failures) {
        converting = false;
        fault = failure;
        nir::Opt101Reading reading{};
        const uint32_t before = now;
        const char *err = nir::readOpt101(reading);
        assert(err && std::strcmp(err, failure == Fault::noAdc ? "ads1115_missing" : "ads1115_read") == 0);
        assert(now - before < 100 && light() == 2 && nir::activeLedPhase() == 2);
    }
    optOnly = false;
    fault = Fault::none;
    assert(nir::stopLedTest() == LedState::Stopped);
    checkOff();
    now += 1000;
    assert(!nir::takeOpt101Slot());
    now = conversions = 0;
}

static void checkRegisterInspection()
{
    optOnly = inspectingRegisters = true;
    nir::ads1115::Registers regs{};
    for (uint16_t initial : {0x8583, 0x0000, 0xFFFF, 0x0220, 0xC283, 0x4383}) {
        config = initial;
        registerReads = 0;
        assert(nir::ads1115::readRegisters(regs) == nullptr);
        assert(registerReads == 5 && regs.config == initial);
        assert(regs.configRepeat == initial && regs.configStop == initial);
        assert(regs.lowThreshold == 0x8000 && regs.highThreshold == 0x7FFF);
        assert(config == initial && !conversions);
    }
    fault = Fault::shortRead;
    registerReads = 0;
    const char *error = nir::ads1115::readRegisters(regs);
    assert(error && std::strcmp(error, "ads1115_read") == 0 && registerReads == 2);
    fault = Fault::noAdc;
    error = nir::ads1115::readRegisters(regs);
    assert(error && std::strcmp(error, "ads1115_missing") == 0);
    fault = Fault::none;
    inspectingRegisters = false;
    for (uint16_t initial : {0x0000, 0xFFFF, 0x0220, 0xC283, 0x4383, 0xC380}) {
        config = initial;
        uint16_t observed = 123;
        nir::Opt101Reading sample{55};
        error = nir::readOpt101(sample, &observed);
        assert(error && std::strcmp(error, initial == 0x4383 ? "ads1115_busy" : "ads1115_config") == 0);
        assert(config == initial && observed == initial && sample.raw == 55 && !conversions);
    }
    optOnly = false;
    config = 0x8583;
    checkOff();
}

static void checkReadyPinConfig()
{
    // Real U1 snapshot after an MCU reset: A0, +/-4.096 V, 128 SPS, RDY enabled.
    optOnly = true;
    config = 0xC380;
    thresholdLow = 0x0000;
    thresholdHigh = 0x8000;
    nir::Opt101Reading sample{55};
    fault = Fault::shortRead;
    const char *error = nir::readOpt101(sample);
    assert(error && std::strcmp(error, "ads1115_read") == 0 && config == 0xC380);
    fault = Fault::none;
    config = 0x4380;
    error = nir::readOpt101(sample);
    assert(error && std::strcmp(error, "ads1115_busy") == 0);
    assert(config == 0x4380 && !conversions && sample.raw == 55);
    config = 0xC380;
    optRaw = 84;
    uint16_t observed;
    assert(!nir::readOpt101(sample, &observed) && observed == 0xC380);
    assert(config == 0xC383 && sample.raw == 84 && conversions == 1);
    optRaw = 85;
    assert(!nir::readOpt101(sample, &observed) && observed == 0xC383);
    assert(sample.raw == 85 && conversions == 2);
    thresholdLow = 0x8000;
    thresholdHigh = 0x7FFF;
    optOnly = false;
    now = conversions = 0;
    checkOff();
}

static void checkOptWatch()
{
    using nir::LedState;
    now = UINT32_MAX - 500;
    const uint32_t start = now;
    assert(nir::startOptWatch() == LedState::Watching);
    checkOff();
    now += 19;
    assert(!nir::takeOpt101Slot());
    ++now;
    assert(nir::takeOpt101Slot() && !nir::takeOpt101Slot());
    now += 500;
    assert(nir::startOptWatch() == LedState::Watching);
    now = start + 1019;
    assert(!nir::takeOpt101Slot());
    ++now;
    assert(nir::takeOpt101Slot());
    now = start + 32500; // A long pause skips old samples without drifting.
    assert(nir::updateLedTest() == LedState::Watching);
    assert(nir::takeOpt101Slot() && !nir::takeOpt101Slot());
    now = start + 33019;
    assert(!nir::takeOpt101Slot());
    ++now;
    assert(nir::takeOpt101Slot());
    checkOff();
    assert(nir::startLedTest() == LedState::Running && light() == 1);
    assert(nir::startOptWatch() == LedState::Watching);
    checkOff();
    high[0] = false; // A GPIO drops unexpectedly while monitoring the background.
    assert(nir::currentLedState() == LedState::Watching);
    assert(nir::updateLedTest() == LedState::Fault);
    checkOff();
    now += 1000;
    assert(!nir::takeOpt101Slot());
    assert(nir::startOptWatch() == LedState::Watching);
    assert(nir::stopLedTest() == LedState::Stopped);
    now += 1000;
    assert(!nir::takeOpt101Slot());
    now = 0;
}

static void checkOptMeasure()
{
    nir::Opt101Frame frame{};
    assert(nir::startLedTest() == nir::LedState::Running);
    const char *err = nir::captureOpt101(frame);
    assert(err && std::strcmp(err, "led_test_busy") == 0 && light() == 1 && !conversions);
    assert(nir::stopLedTest() == nir::LedState::Stopped);
    measuringOpt = true;
    config = 0x8583;
    assert(nir::captureOpt101(frame) == nullptr);
    assert(conversions == 3 && optPulses == 2 && now >= 60);
    assert(frame.dark.raw == 64 && frame.lit[0].raw == 10960 && frame.lit[1].raw == 32);
    checkOff();

    struct Case {
        Fault fault;
        unsigned completed, pulses;
    };
    const Case cases[] = {{Fault::noAdc, 0, 0},     {Fault::darkRead, 0, 0}, {Fault::firstLed, 1, 1},
                          {Fault::shortRead, 2, 2}, {Fault::busy, 2, 2},     {Fault::adcReset, 2, 2}};
    for (const auto &test : cases) {
        converting = false;
        fault = test.fault;
        now = conversions = optPulses = 0;
        assert(nir::captureOpt101(frame) != nullptr);
        assert(conversions == test.completed && optPulses == test.pulses && now < 200);
        checkOff();
    }
    fault = Fault::none;
    now = conversions = optPulses = 0;
    stuckHigh = true;
    err = nir::captureOpt101(frame);
    stuckHigh = false;
    assert(err && std::strcmp(err, "led_gpio_readback") == 0 && conversions == 1);
    checkOff();
    measuringOpt = false;
    now = conversions = 0;
}

static void checkAveragedAcquisition()
{
    nir::AdsDiagnostic adc{};
    nir::Opt101AvgFrame frame{};
    assert(nir::startLedTest() == nir::LedState::Running);
    const char *error = nir::diagnoseAds1115(adc);
    assert(error && std::strcmp(error, "led_test_busy") == 0);
    error = nir::captureOpt101(frame);
    assert(error && std::strcmp(error, "led_test_busy") == 0 && !conversions && light() == 1);
    assert(nir::stopLedTest() == nir::LedState::Stopped);

    optOnly = diagnosing = true; // No LED writes, no other I2C devices.
    config = 0x8583;
    for (int16_t base : {63, 15999, 32766, -32768}) {
        now = conversions = 0;
        optRaw = base;
        assert(nir::diagnoseAds1115(adc) == nullptr && conversions == 102);
        assert(adc.a0.meanRaw == base + 0.5 && adc.a0.minRaw == base && adc.a0.maxRaw == base + 1);
        assert(std::abs(adc.a0.stddevRaw - std::sqrt(25.0 / 99)) < 1e-9);
        assert(adc.a0.over2V() == (base > 15999));
        assert(adc.a2Raw == -1 && adc.a3Raw == 2);
        checkOff();
    }
    for (unsigned index : {50u, 100u, 101u}) {
        now = conversions = 0;
        failAt = index;
        error = nir::diagnoseAds1115(adc);
        assert(error && std::strcmp(error, "ads1115_read") == 0 && conversions == index);
        checkOff();
    }
    optOnly = diagnosing = false;

    measuringOpt = true;
    groupSize = 8;
    failAt = UINT32_MAX;
    now = conversions = optPulses = 0;
    assert(nir::captureOpt101(frame) == nullptr && conversions == 24 && optPulses == 2);
    assert(now >= 60 && frame.dark.meanRaw == 64.25 && frame.lit[1].meanRaw == -1.75);
    assert(std::abs(frame.dark.volts() - 0.00803125) < 1e-9);
    assert(std::abs(frame.dark.stddevRaw - std::sqrt(0.5)) < 1e-9);
    assert(frame.lit[0].volts() < 2.0 && frame.lit[0].over2V()); // One high outlier.
    assert(!frame.dark.over2V() && !frame.lit[1].over2V());
    checkOff();
    for (unsigned index : {7u, 11u, 23u}) {
        now = conversions = optPulses = 0;
        failAt = index;
        error = nir::captureOpt101(frame);
        assert(error && std::strcmp(error, "ads1115_read") == 0);
        assert(conversions == index && optPulses == index / 8);
        checkOff();
    }
    failAt = UINT32_MAX;
    now = conversions = optPulses = 0;
    fault = Fault::ledLost;
    error = nir::captureOpt101(frame);
    stuckHigh = false;
    fault = Fault::none;
    assert(error && std::strcmp(error, "led_gpio_readback") == 0);
    assert(conversions == 11 && optPulses == 1);
    checkOff();
    groupSize = 1;
    measuringOpt = false;
    now = conversions = optPulses = 0;
}

static void checkSerialInput()
{
    SerialCommandBuffer input;
    const auto check = [&input](const char *keys, const char *expected) {
        while (*keys)
            assert(input.push(*keys++) == nullptr);
        const char *command = input.push('\r');
        assert(command && std::strcmp(command, expected) == 0);
        assert(input.push('\n') == nullptr);
    };
    check("Start", "Start");
    check("Starx\bt", "Start");
    check(" \tStoX\177p  ", "Stop");
    check("\bStart ", "Start");
    check("Sta rt", "Sta rt");
    check("Start\033[A", "");
    check("Start12345678901\b\b\b\b\b\b\b\b\b\b\b", "");
    check("Stop", "Stop");
}

static void checkFrameFaults()
{
    nir::Frame frame{};
    config = 0x8583;
    high[0] = false; // A bad background would also contaminate the ambient sample.
    const char *error = nir::capture(frame);
    assert(error && std::strcmp(error, "led_gpio_readback") == 0);
    assert(!ambientEnabled && !conversions);
    checkOff();

    // Reject both a missing pulse and a pulse lost between A0 and A1.
    for (Fault failure : {Fault::none, Fault::ledLost}) {
        now = conversions = 0;
        stuckHigh = failure == Fault::none;
        fault = failure;
        error = nir::capture(frame);
        stuckHigh = false;
        assert(error && std::strcmp(error, "led_gpio_readback") == 0);
        assert(conversions == (failure == Fault::none ? 2u : 3u));
        checkOff();
    }
    fault = Fault::none;
    now = conversions = 0;
    for (uint16_t initial : {0xC283, 0x4383, 0xFFFF}) {
        config = initial;
        error = nir::capture(frame);
        assert(error && std::strcmp(error, "ads1115_dark") == 0);
        assert(config == initial && !conversions);
        checkOff();
    }
    now = 0;
    config = 0x8583;
}

static void checkOfflineCommands()
{
    using nir::Command;
    const nir::BootInfo offline{false, 3};
    // An unavailable bus must not cause I2C operations, even for diagnostics.
    testingLeds = true;
    for (auto cmd : {Command::Opt101, Command::OptMeasure, Command::OptAverage, Command::Diagnose,
                     Command::Registers, Command::Scan, Command::Measure, Command::Status}) {
        const auto reply = nir::execute(cmd, offline);
        assert(reply.error && std::strcmp(reply.error, "i2c_init") == 0);
        assert(reply.leds.allOff());
    }
    assert(nir::execute(Command::Start, offline).leds.activePin == 18);
    const auto stopped = nir::execute(Command::Stop, offline);
    assert(!stopped.error && stopped.leds.allOff() && stopped.leds.state == nir::LedState::Stopped);
    testingLeds = false;
    checkOff();
}

int main()
{
    checkSerialInput();
    assert(nir::begin() && light() == 0);
    checkLedTest();
    checkOfflineCommands();
    checkOpt101();
    checkRegisterInspection();
    checkReadyPinConfig();
    checkOptWatch();
    checkOptMeasure();
    checkAveragedAcquisition();
    checkFrameFaults();
    const auto devices = nir::probe();
    assert(devices.ads1115Ack && devices.tmp117 && devices.tsl2591);
    nir::Frame frame{};
    assert(nir::capture(frame) == nullptr && conversions == 6 && light() == 0);
    assert(frame.temperatureC == -1.5f && frame.ch0 == 0x1234 && frame.ch1 == 0x5678);
    assert(frame.dark.opt101 == -2 && frame.dark.reference == 1001);
    for (int i = 0; i < 2; ++i) {
        assert(frame.lit[i].opt101 == 1002 + 2 * i);
        assert(frame.lit[i].reference == 1003 + 2 * i);
    }

    struct Case {
        Fault fault;
        const char *message;
        unsigned completed;
    };
    const Case cases[] = {
        {Fault::noAdc, "ads1115_missing", 0},   {Fault::wrongTmp, "tmp117_id", 0},
        {Fault::wrongTsl, "tsl2591_id", 0},     {Fault::tmpReset, "tmp117_read", 0},
        {Fault::tslInvalid, "tsl2591_read", 0}, {Fault::darkRead, "ads1115_dark", 0},
        {Fault::firstLed, "ads1115_lit", 2},    {Fault::shortRead, "ads1115_lit", 4},
        {Fault::busy, "ads1115_lit", 4},        {Fault::adcReset, "ads1115_lit", 4},
    };
    for (const auto &test : cases) {
        fault = test.fault;
        conversions = 0;
        now = 0;
        const char *error = nir::capture(frame);
        assert(error && std::strcmp(error, test.message) == 0);
        assert(conversions == test.completed && light() == 0 && !ambientEnabled);
    }
    return 0;
}
