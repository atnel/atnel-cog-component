// ==========================================================================
// ATNEL COG 2x16 - ST7032i I2C Character LCD component for ESPHome
// Based on MK_LCD ver 3.0 by Miroslaw Kardas (ATNEL)
// Ported to ESPHome C++ component
// ==========================================================================

#include "atnel_cog_2x16_st7032.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"

#include <cstdio>

namespace esphome {
namespace atnel_cog_2x16_st7032 {

static const char *const TAG = "atnel_cog_2x16_st7032";

// -----------------------------------------------------------------------
// Low-level I2C write: control byte + one command/data byte
// Returns false when the transfer failed. After the first failure all
// further writes of the current cycle are skipped, so a missing display
// costs one failed transfer per update instead of several dozen.
// -----------------------------------------------------------------------
bool AtnelCogDisplay::write_raw_(uint8_t control, uint8_t value) {
    if( !this->bus_ok_ ) {
        return false;
    }
    const uint8_t buf[2] = { control, value };
    if( this->write(buf, 2) != i2c::ERROR_OK ) {
        this->bus_ok_ = false;
        return false;
    }
    delayMicroseconds(ST7032_WRITE_DELAY_US);
    return true;
}

// -----------------------------------------------------------------------
// Write single character with CGRAM remapping (0x80-0x87 -> 0x00-0x07)
// This is the MK_LCD technique which keeps code 0x00 out of C strings
// Text is clipped at the end of the line
// -----------------------------------------------------------------------
void AtnelCogDisplay::write_char_(char c) {
    if( this->cursor_col_ >= ST7032_COLUMNS ) {
        return;
    }
    uint8_t ch = static_cast<uint8_t>(c);
    // Remap 0x80-0x87 to 0x00-0x07 for user-defined characters
    if( ch >= 0x80 && ch <= 0x87 ) {
        ch = ch & 0x07;
    }
    this->write_data_(ch);
    this->cursor_col_++;
}

// -----------------------------------------------------------------------
// ST7032 initialization sequence (from MK_LCD blueprint)
// Returns false when the display did not acknowledge the transfers
// -----------------------------------------------------------------------
bool AtnelCogDisplay::init_display_() {
    // Hardware reset via RST pin (if configured)
    if( this->reset_pin_ != nullptr ) {
        this->reset_pin_->digital_write(false);  // RST LOW
        delay(10);
        this->reset_pin_->digital_write(true);   // RST HIGH - release
    }

    // Wait for power stabilization (after hardware reset)
    delay(40);

    // Function set: 8-bit, 2-line, instruction table 1 (IS=1)
    this->write_command_(ST7032_FUNCTION_SET
        | ST7032_FUNC_DL
        | ST7032_FUNC_N
        | ST7032_FUNC_IS);

    // Internal oscillator frequency: 1/4 bias, F2 adjustment
    this->write_command_(ST7032_OSC_FREQ
        | ST7032_OSC_BS
        | ST7032_OSC_F2);

    // Power/ICON/Contrast: ICON display on (no booster yet - contrast sets it)
    this->write_command_(ST7032_POWER_ICON
        | ST7032_POWER_Ion);

    // Set contrast (this also enables booster via ST7032_POWER_Bon)
    this->set_contrast_value(this->contrast_);

    // Follower control: follower on, Rab2
    this->write_command_(ST7032_FOLLOWER
        | ST7032_FOLLOWER_Fon
        | ST7032_FOLLOWER_Rab2);

    // No display on the bus - skip the stabilization delay
    if( !this->bus_ok_ ) {
        return false;
    }

    // CRITICAL: wait for follower circuit and booster to stabilize
    delay(200);

    // Display ON, cursor and blink as last requested
    this->display_control_ |= ST7032_DISPLAY_D;
    this->write_command_(ST7032_DISPLAY_ON_OFF | this->display_control_);

    delayMicroseconds(300);

    this->clear();

    if( !this->user_characters_.empty() ) {
        this->load_user_characters_();
    }

    return this->bus_ok_;
}

// -----------------------------------------------------------------------
// Load user-defined characters into CGRAM
// -----------------------------------------------------------------------
void AtnelCogDisplay::load_user_characters_() {
    // Switch to normal instruction table (IS=0) for CGRAM access
    this->write_command_(ST7032_FUNCTION_SET
        | ST7032_FUNC_DL
        | ST7032_FUNC_N);

    for( const auto &uc : this->user_characters_ ) {
        // Set CGRAM address: position * 8
        this->write_command_(ST7032_SET_CGRAM | (uc.position << 3));
        for( uint8_t i = 0; i < 8; i++ ) {
            this->write_data_(uc.data[i]);
        }
    }

    // Switch back to instruction table 1 (IS=1)
    this->write_command_(ST7032_FUNCTION_SET
        | ST7032_FUNC_DL
        | ST7032_FUNC_N
        | ST7032_FUNC_IS);

    // Return cursor to DDRAM
    this->write_command_(ST7032_SET_DDRAM | ST7032_LINE1_ADDR);
    this->cursor_col_ = 0;
    this->cursor_row_ = 0;
}

// -----------------------------------------------------------------------
// Bus state after a display cycle: one log line per failure and one per
// recovery, component warning flag follows the bus state
// -----------------------------------------------------------------------
void AtnelCogDisplay::report_bus_state_() {
    if( this->bus_ok_ ) {
        if( this->bus_error_reported_ ) {
            ESP_LOGI(TAG, "I2C communication restored");
            this->bus_error_reported_ = false;
            this->status_clear_warning();
        }
        return;
    }

    // Display lost - it has to be initialized again once it responds
    this->needs_init_ = true;
    if( !this->bus_error_reported_ ) {
        ESP_LOGW(TAG, "I2C communication failed (address 0x%02X) - retrying on every update", this->address_);
        this->bus_error_reported_ = true;
        this->status_set_warning();
    }
}

// -----------------------------------------------------------------------
// ESPHome component: setup
// -----------------------------------------------------------------------
void AtnelCogDisplay::setup() {
    ESP_LOGCONFIG(TAG, "Setting up ATNEL COG ST7032 display...");

    if( this->backlight_pin_ != nullptr ) {
        this->backlight_pin_->setup();
        this->backlight_pin_->digital_write(this->backlight_state_);
    }
    if( this->reset_pin_ != nullptr ) {
        this->reset_pin_->setup();
        this->reset_pin_->digital_write(true);
    }

    this->bus_ok_ = true;
    if( !this->init_display_() ) {
        ESP_LOGE(TAG, "No response from ST7032 at I2C address 0x%02X", this->address_);
        this->mark_failed();
        return;
    }

    ESP_LOGCONFIG(TAG, "ATNEL COG ST7032 display initialized successfully");
}

// -----------------------------------------------------------------------
// ESPHome component: update (called every update_interval)
// -----------------------------------------------------------------------
void AtnelCogDisplay::update() {
    // New cycle - the bus gets one more attempt
    this->bus_ok_ = true;

    // Display was lost at runtime - bring it up again before drawing
    if( this->needs_init_ ) {
        if( !this->init_display_() ) {
            this->report_bus_state_();
            return;
        }
        this->needs_init_ = false;
    }

    // Clear display before re-rendering
    this->clear();

    if( this->writer_ ) {
        this->writer_(*this);
    }

    this->report_bus_state_();
}

// -----------------------------------------------------------------------
// ESPHome component: dump_config
// -----------------------------------------------------------------------
void AtnelCogDisplay::dump_config() {
    ESP_LOGCONFIG(TAG, "ATNEL COG ST7032 I2C LCD:");
    ESP_LOGCONFIG(TAG, "  Dimensions: %ux%u", ST7032_COLUMNS, ST7032_ROWS);
    ESP_LOGCONFIG(TAG, "  Contrast: %u", this->contrast_);
    ESP_LOGCONFIG(TAG, "  User characters: %u", static_cast<unsigned>(this->user_characters_.size()));
    LOG_PIN("  Reset Pin: ", this->reset_pin_);
    LOG_PIN("  Backlight Pin: ", this->backlight_pin_);
    LOG_I2C_DEVICE(this);
    LOG_UPDATE_INTERVAL(this);
    if( this->is_failed() ) {
        ESP_LOGE(TAG, "  Communication with ST7032 failed!");
    }
}

// -----------------------------------------------------------------------
// Set user character (called from Python codegen)
// -----------------------------------------------------------------------
void AtnelCogDisplay::set_user_character(uint8_t position, const std::vector<uint8_t> &data) {
    UserCharacter uc{};
    uc.position = position;
    for( uint8_t i = 0; i < 8 && i < data.size(); i++ ) {
        uc.data[i] = data[i];
    }
    this->user_characters_.push_back(uc);
}

// -----------------------------------------------------------------------
// Public API: print
// -----------------------------------------------------------------------
void AtnelCogDisplay::print(const char *str) {
    while( *str ) {
        this->write_char_(*str++);
    }
}

void AtnelCogDisplay::print(uint8_t column, uint8_t row, const char *str) {
    this->set_cursor(column, row);
    this->print(str);
}

// -----------------------------------------------------------------------
// Public API: printf
// -----------------------------------------------------------------------
void AtnelCogDisplay::vprintf_(const char *format, va_list args) {
    char buf[ST7032_TEXT_BUFFER_SIZE];
    vsnprintf(buf, sizeof(buf), format, args);
    this->print(buf);
}

void AtnelCogDisplay::printf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    this->vprintf_(format, args);
    va_end(args);
}

void AtnelCogDisplay::printf(uint8_t column, uint8_t row, const char *format, ...) {
    this->set_cursor(column, row);
    va_list args;
    va_start(args, format);
    this->vprintf_(format, args);
    va_end(args);
}

// -----------------------------------------------------------------------
// Public API: strftime
// -----------------------------------------------------------------------
void AtnelCogDisplay::strftime(const char *format, ESPTime time) {
    char buf[ST7032_TEXT_BUFFER_SIZE];
    size_t ret = time.strftime(buf, sizeof(buf), format);
    if( ret > 0 ) {
        this->print(buf);
    }
}

void AtnelCogDisplay::strftime(uint8_t column, uint8_t row, const char *format, ESPTime time) {
    this->set_cursor(column, row);
    this->strftime(format, time);
}

// -----------------------------------------------------------------------
// Public API: cursor / display control
// -----------------------------------------------------------------------
void AtnelCogDisplay::set_cursor(uint8_t column, uint8_t row) {
    if( column >= ST7032_COLUMNS || row >= ST7032_ROWS ) {
        return;
    }
    this->cursor_col_ = column;
    this->cursor_row_ = row;

    uint8_t addr = (row == 0) ? ST7032_LINE1_ADDR : ST7032_LINE2_ADDR;
    this->write_command_(ST7032_SET_DDRAM | (addr + column));
}

void AtnelCogDisplay::clear() {
    if( this->write_command_(ST7032_CLEAR_DISPLAY) ) {
        delayMicroseconds(ST7032_HOME_CLEAR_DELAY_US);
    }
    this->cursor_col_ = 0;
    this->cursor_row_ = 0;
}

void AtnelCogDisplay::clear_line(uint8_t line) {
    if( line >= ST7032_ROWS ) {
        return;
    }
    this->set_cursor(0, line);
    for( uint8_t i = 0; i < ST7032_COLUMNS; i++ ) {
        this->write_data_(' ');
    }
    this->set_cursor(0, line);
}

void AtnelCogDisplay::cursor_on() {
    this->display_control_ |= ST7032_DISPLAY_C;
    this->write_command_(ST7032_DISPLAY_ON_OFF | this->display_control_);
}

void AtnelCogDisplay::cursor_off() {
    this->display_control_ &= ~ST7032_DISPLAY_C;
    this->write_command_(ST7032_DISPLAY_ON_OFF | this->display_control_);
}

void AtnelCogDisplay::blink_on() {
    this->display_control_ |= ST7032_DISPLAY_B;
    this->write_command_(ST7032_DISPLAY_ON_OFF | this->display_control_);
}

void AtnelCogDisplay::blink_off() {
    this->display_control_ &= ~ST7032_DISPLAY_B;
    this->write_command_(ST7032_DISPLAY_ON_OFF | this->display_control_);
}

void AtnelCogDisplay::set_contrast_value(uint8_t value) {
    // Wrap-around behavior (MK_LCD style) - useful for encoder-based adjustment
    if( value > ST7032_CONTRAST_MAX ) {
        value = ST7032_CONTRAST_MIN;
    }
    this->contrast_ = value;
    // Low 4 bits of contrast
    this->write_command_(ST7032_CONTRAST_SET | (value & 0x0F));
    // High 2 bits of contrast + booster ON
    this->write_command_((value >> 4) | ST7032_POWER_ICON | ST7032_POWER_Bon);
}

// -----------------------------------------------------------------------
// Public API: backlight (separate GPIO pin, not part of the I2C interface)
// Without backlight_pin in the configuration only the state flag changes
// -----------------------------------------------------------------------
void AtnelCogDisplay::set_backlight(bool on) {
    this->backlight_state_ = on;
    if( this->backlight_pin_ != nullptr ) {
        this->backlight_pin_->digital_write(on);
    }
}

}  // namespace atnel_cog_2x16_st7032
}  // namespace esphome
