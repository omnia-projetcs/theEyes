#include "Board.h"

#include <Arduino.h>
#include <Wire.h>
#include <cstdlib>
#include <cstring>
#include <sys/time.h>

#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "src/lcd/WavesharePanelInit.h"

namespace {
constexpr int backlightPin = 5;
constexpr int touchInterruptPin = 4;
constexpr int bootButtonPin = 0;
constexpr uint32_t buttonDebounceMs = 30;
constexpr uint8_t expander = 0x20;
constexpr uint8_t touchController = 0x15;
constexpr uint8_t rtc = 0x51;  // PCF85063, stored in UTC.
constexpr uint8_t rtcSeconds = 0x04;
constexpr uint8_t rtcStop = 0x20;
constexpr uint8_t rtc12HourMode = 0x02;
constexpr time_t earliestClock = 1577836800;
constexpr int64_t afterLastClock = 4102444800LL;
constexpr uint8_t resetMask = 0x03;  // EXIO1 (touch) and EXIO2 (LCD).
constexpr int stripRows = 30;
constexpr size_t stripBytes = Board::size * stripRows * sizeof(uint16_t);

esp_lcd_panel_handle_t panel = nullptr;
SemaphoreHandle_t transferDone = nullptr;
uint16_t *strip = nullptr;
volatile bool touchPending = false;
bool rawButtonPressed = false;
bool stableButtonPressed = false;
bool dimmable = false;
uint32_t buttonChangedAt = 0;

void ARDUINO_ISR_ATTR onTouch() {
    touchPending = true;
}

bool buttonTapped() {
    const uint32_t now = millis();
    const bool pressed = digitalRead(bootButtonPin) == LOW;
    if (pressed != rawButtonPressed) {
        rawButtonPressed = pressed;
        buttonChangedAt = now;
    }
    if (pressed == stableButtonPressed || now - buttonChangedAt < buttonDebounceMs) {
        return false;
    }
    stableButtonPressed = pressed;
    return pressed;
}

bool onTransferDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *context) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(context), &woken);
    return woken == pdTRUE;
}

bool readRegister(uint8_t device, uint8_t reg, uint8_t *data, size_t length) {
    Wire.beginTransmission(device);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(device, length) != length) {
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        data[i] = Wire.read();
    }
    return true;
}

bool writeRegister(uint8_t device, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(device);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

int decodeBcd(uint8_t value) {
    return (value >> 4) * 10 + (value & 0x0F);
}

uint8_t encodeBcd(int value) {
    return ((value / 10) << 4) | (value % 10);
}

void startLocalClock() {
    // Interpret the RTC fields in UTC before switching the display to Paris time.
    setenv("TZ", "UTC0", 1);
    tzset();
    uint8_t control = 0;
    uint8_t fields[7] = {};
    if (readRegister(rtc, 0x00, &control, 1) && !(control & (rtcStop | rtc12HourMode))
        && readRegister(rtc, rtcSeconds, fields, sizeof(fields)) && !(fields[0] & 0x80)) {
        std::tm saved = {};
        saved.tm_sec = decodeBcd(fields[0] & 0x7F);
        saved.tm_min = decodeBcd(fields[1] & 0x7F);
        saved.tm_hour = decodeBcd(fields[2] & 0x3F);
        saved.tm_mday = decodeBcd(fields[3] & 0x3F);
        saved.tm_mon = decodeBcd(fields[5] & 0x1F) - 1;
        saved.tm_year = decodeBcd(fields[6]) + 100;
        if (saved.tm_sec < 60 && saved.tm_min < 60 && saved.tm_hour < 24
            && saved.tm_mday >= 1 && saved.tm_mday <= 31 && saved.tm_mon >= 0 && saved.tm_mon < 12) {
            const time_t timestamp = std::mktime(&saved);
            if (timestamp >= earliestClock && timestamp < afterLastClock) {
                const timeval wallTime = {timestamp, 0};
                settimeofday(&wallTime, nullptr);
            }
        }
    }
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
}

bool resetPeripherals() {
    constexpr uint8_t outputRegister = 0x01;
    constexpr uint8_t configRegister = 0x03;
    uint8_t output = 0;
    uint8_t config = 0;
    if (!readRegister(expander, outputRegister, &output, 1)
        || !readRegister(expander, configRegister, &config, 1)
        || !writeRegister(expander, outputRegister, output & ~resetMask)
        || !writeRegister(expander, configRegister, config & ~resetMask)) {
        return false;
    }
    delay(12);
    if (!writeRegister(expander, outputRegister, output | resetMask)) {
        return false;
    }
    delay(60);
    return true;
}

bool check(esp_err_t result, const char *operation) {
    if (result != ESP_OK) {
        Serial.printf("theEyes: %s: %s\n", operation, esp_err_to_name(result));
    }
    return result == ESP_OK;
}
}

bool Board::begin() {
    pinMode(backlightPin, OUTPUT);
    digitalWrite(backlightPin, LOW);
    if (!Wire.begin(11, 10, 400000) || !resetPeripherals()) {
        Serial.println("theEyes: I2C expander unavailable");
        return false;
    }
    startLocalClock();
    pinMode(bootButtonPin, INPUT_PULLUP);
    rawButtonPressed = stableButtonPressed = digitalRead(bootButtonPin) == LOW;
    pinMode(touchInterruptPin, INPUT_PULLUP);
    writeRegister(touchController, 0xFE, 1);
    attachInterrupt(touchInterruptPin, onTouch, FALLING);

    transferDone = xSemaphoreCreateBinary();
    strip = static_cast<uint16_t *>(heap_caps_malloc(stripBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
    if (!transferDone || !strip) {
        Serial.println("theEyes: LCD DMA allocation failed");
        return false;
    }

    spi_bus_config_t bus = {};
    bus.data0_io_num = 46;
    bus.data1_io_num = 45;
    bus.sclk_io_num = 40;
    bus.data2_io_num = 42;
    bus.data3_io_num = 41;
    bus.data4_io_num = -1;
    bus.data5_io_num = -1;
    bus.data6_io_num = -1;
    bus.data7_io_num = -1;
    bus.max_transfer_sz = stripBytes;
    bus.flags = SPICOMMON_BUSFLAG_MASTER;
    if (!check(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), "SPI init")) {
        return false;
    }

    esp_lcd_panel_io_spi_config_t ioConfig = {};
    ioConfig.cs_gpio_num = 21;
    ioConfig.dc_gpio_num = -1;
    ioConfig.pclk_hz = 5000000;
    ioConfig.trans_queue_depth = 1;
    ioConfig.lcd_cmd_bits = 32;
    ioConfig.lcd_param_bits = 8;
    ioConfig.flags.quad_mode = true;
    const auto host = static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST);
    esp_lcd_panel_io_handle_t io = nullptr;
    if (!check(esp_lcd_new_panel_io_spi(host, &ioConfig, &io), "LCD probe init")) {
        return false;
    }

    // Waveshare uses the panel ID to choose between two ST77916 init tables.
    constexpr int readPanelId = (0x0B << 24) | (0x04 << 8);
    uint8_t id[4] = {};
    const bool readId = esp_lcd_panel_io_rx_param(io, readPanelId, id, sizeof(id)) == ESP_OK;
    Serial.printf("theEyes: LCD ID %02X %02X %02X %02X\n", id[0], id[1], id[2], id[3]);
    if (!check(esp_lcd_panel_io_del(io), "LCD probe cleanup")) {
        return false;
    }

    ioConfig.pclk_hz = 40000000;
    ioConfig.on_color_trans_done = onTransferDone;
    ioConfig.user_ctx = transferDone;
    st77916_vendor_config_t variant = {};
    variant.flags.use_qspi_interface = true;
    if (readId && id[0] == 0 && id[1] == 2 && id[2] == 0x7F && id[3] == 0x7F) {
        variant.init_cmds = wavesharePanelInit;
        variant.init_cmds_size = sizeof(wavesharePanelInit) / sizeof(wavesharePanelInit[0]);
    }

    esp_lcd_panel_dev_config_t panelConfig = {};
    panelConfig.reset_gpio_num = -1;  // Reset is wired through the I2C expander.
    panelConfig.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    panelConfig.data_endian = LCD_RGB_DATA_ENDIAN_BIG;
    panelConfig.bits_per_pixel = 16;
    panelConfig.vendor_config = &variant;
    return check(esp_lcd_new_panel_io_spi(host, &ioConfig, &io), "LCD SPI init")
        && check(esp_lcd_new_panel_st77916(io, &panelConfig, &panel), "ST77916 init")
        && check(esp_lcd_panel_reset(panel), "LCD reset")
        && check(esp_lcd_panel_init(panel), "LCD configure")
        && check(esp_lcd_panel_disp_on_off(panel, true), "LCD enable");
}

bool Board::draw(const uint16_t *pixels, bool doublePixels) {
    static_assert(size % stripRows == 0 && stripRows % 2 == 0);
    for (int y = 0; y < size; y += stripRows) {
        if (doublePixels) {
            // Write the enlarged pixels directly to the existing DMA strip.
            expand2x(pixels + (y / 2) * (size / 2), strip, stripRows / 2);
        } else {
            std::memcpy(strip, pixels + y * size, stripBytes);
        }
        if (!check(esp_lcd_panel_draw_bitmap(panel, 0, y, size, y + stripRows, strip), "LCD draw")
            || xSemaphoreTake(transferDone, pdMS_TO_TICKS(160)) != pdTRUE) {
            return false;
        }
    }
    return true;
}

bool Board::tapped() {
    const bool buttonTap = buttonTapped();
    if (!touchPending) {
        return buttonTap;
    }
    touchPending = false;
    uint8_t report[4] = {};
    if (!readRegister(touchController, 0x01, report, sizeof(report))) {
        return buttonTap;
    }
    return buttonTap || report[0] == 0x05 || (report[1] != 0 && (report[2] >> 6) == 0);
}

void Board::lightOn() {
    dimmable = ledcAttach(backlightPin, 20000, 10);
    if (dimmable) {
        setBrightness(0);
    } else {
        digitalWrite(backlightPin, HIGH);
    }
}

void Board::setBrightness(uint8_t percent) {
    if (dimmable) {
        ledcWrite(backlightPin, percent ? 1023 * percent / 100 : 570);
    }
}

bool Board::syncClock(time_t timestamp) {
    if (timestamp < earliestClock || timestamp >= afterLastClock) {
        return false;
    }
    const timeval wallTime = {timestamp, 0};
    if (settimeofday(&wallTime, nullptr) != 0) {
        return false;
    }

    std::tm utc = {};
    uint8_t control = 0;
    if (gmtime_r(&timestamp, &utc) && readRegister(rtc, 0x00, &control, 1)
        && writeRegister(rtc, 0x00, control & ~(rtcStop | rtc12HourMode))) {
        const uint8_t fields[] = {
            encodeBcd(utc.tm_sec), encodeBcd(utc.tm_min), encodeBcd(utc.tm_hour), encodeBcd(utc.tm_mday),
            encodeBcd(utc.tm_wday), encodeBcd(utc.tm_mon + 1), encodeBcd(utc.tm_year - 100),
        };
        Wire.beginTransmission(rtc);
        Wire.write(rtcSeconds);
        Wire.write(fields, sizeof(fields));
        Wire.endTransmission();
    }
    return true;
}

time_t Board::clockTimestamp() {
    const time_t timestamp = std::time(nullptr);
    return timestamp >= earliestClock && timestamp < afterLastClock ? timestamp : 0;
}

bool Board::localClock(std::tm &local) {
    const time_t timestamp = clockTimestamp();
    return timestamp && localtime_r(&timestamp, &local) != nullptr;
}
