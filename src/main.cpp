#include <Arduino.h>
#include <Adafruit_TCA8418.h>
#include "chip8.h"
#include "roms.h"
#include "keypad.h"
#include "tft_menu.h"
#include "audio.h"
#include "settings_menu.h"
#include "file_picker.h"
#include <Wire.h>
#include "lgfx_conf.h"
#include "UI.h"
#include <LovyanGFX.hpp>
#include <SD.h>
#include "bat_cardputer.h"
//#include <Keypad.h>
#include <Preferences.h>
#include <string>

#define SD_SPI_SCK_PIN  40
#define SD_SPI_MISO_PIN 39
#define SD_SPI_MOSI_PIN 14
#define SD_SPI_CS_PIN   12
#define SHORT_VERSION "0.9"
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

const int BUZZER_FREQ = 440;
const int FULLSCREEN_W = 240;
const int FULLSCREEN_H = 120;
const int MENU_OPTION_MAX_CHARACTERS = 21;
const char VERSION_STRING[] = "Version       " SHORT_VERSION "-adv";
static bool sd_available = false;
static const int MAX_SCALE = 4;
static uint16_t framebuffer[64*MAX_SCALE * 32*MAX_SCALE];
#define MAX_ROM_SIZE 3584
static uint8_t sd_rom_buffer[MAX_ROM_SIZE];
static uint32_t rom_crc32 = 0; 
const char* saves_path = "/ch8_saves/";
static LGFX tft;
static Preferences prefs;
static ToneGenerator emulator_audio(BUZZER_FREQ);
CardputerAdvKeypad keypad;

uint32_t crc32_bitwise(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k)
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : (crc >> 1);
    }
    return ~crc;
}

void applyBrightness() {
    int brightness_value = prefs.getInt("Brightness", DISPLAY_DEFAULT_BRIGHTNESS);
    ledcWrite(BL_PIN, (uint8_t) brightness_value);
}

std::string joinOptionAndValue(const MenuOption& option, int value, int new_str_len=MENU_OPTION_MAX_CHARACTERS) {
    std::string tmp(new_str_len, ' ');
    tmp.replace(0, option.name_len, option.name);
    if (option.value_map != nullptr) {
        int value_len = strlen(option.value_map->at(value));
        tmp.replace(new_str_len-value_len, value_len, option.value_map->at(value));
    } 
    else if(option.max_value == 1 && option.min_value == 0) 
    {
        if (value) {
            tmp.replace(new_str_len-2, 2, "on");
        } else {
            tmp.replace(new_str_len-3, 3, "off");
        }
    } else {
        auto value_str = std::to_string(value);
        tmp.replace(new_str_len-value_str.size(), value_str.size(), value_str);
    }
    return tmp;
}

void settingsMenu() {
    std::vector<std::string> settings_vec; 

    settings_vec.reserve(settings_arr.size()+1);
    for (int i = 0; i<settings_arr.size(); ++i) {
        
        int value = prefs.getInt(settings_arr.at(i).name, settings_arr.at(i).default_value);
        if (settings_arr.at(i).value_map != nullptr) {
            if (settings_arr.at(i).value_map->find(value) == settings_arr.at(i).value_map->end()) {
                Serial.print("WARN: The value of preference \"");
                Serial.print(settings_arr.at(i).name);
                Serial.println("\" is invalid and will be reset.");
                value = settings_arr.at(i).value_map->count(settings_arr.at(i).default_value)
                ? settings_arr.at(i).default_value
                : settings_arr.at(i).value_map->begin()->first;
                prefs.putInt(settings_arr.at(i).name, value);

            }
        }
        else if (value > settings_arr.at(i).max_value || value < settings_arr.at(i).min_value || value % settings_arr.at(i).step)
        {
            Serial.print("WARN: The value of preference \"");
            Serial.print(settings_arr.at(i).name);
            Serial.println("\" is out of range and will be reset.");
            value = settings_arr.at(i).default_value;
            prefs.putInt(settings_arr.at(i).name, value);
        }

        settings_vec.push_back(joinOptionAndValue(settings_arr.at(i), value));
            
    }
    settings_vec.push_back(VERSION_STRING);
    TFTMenu settings_menu(tft, settings_vec);
    settings_menu.draw_arrows = false;
    settings_menu.set_title("Settings");
    settings_menu.draw_title();
    settings_menu.draw();
    while (true) {
        keypad.updateKeyStatus();
        if(keypad.keyPressed('.')) {
            if (settings_menu.m_selected < settings_vec.size()-1) {++settings_menu.m_selected;}
            else {settings_menu.m_selected = 0;}
            settings_menu.draw();
        } else if (keypad.keyPressed(';')) {
            if (settings_menu.m_selected > 0) {--settings_menu.m_selected;}
            else {settings_menu.m_selected = settings_vec.size()-1;}
            settings_menu.draw();
        
        } else if (keypad.keyPressed(',') || keypad.keyPressed('/')) {
            if (settings_menu.m_selected >= settings_arr.size()) continue;

            MenuOption selected_option = settings_arr.at(settings_menu.m_selected);
            
            int prev_val = prefs.getInt(selected_option.name, selected_option.default_value);
            int new_val;
            
            if (selected_option.value_map == nullptr) {
                if (keypad.getKey('/'))
                    new_val = { prev_val < selected_option.max_value ? prev_val + selected_option.step :  selected_option.min_value};
                else
                    new_val = { prev_val > selected_option.min_value ? prev_val - selected_option.step  : selected_option.max_value};
            } else {
                auto it = selected_option.value_map->find(prev_val);
                if (keypad.getKey('/')) {
                    new_val = option_next_wrap(selected_option.value_map, it)->first;
                }
                else
                    new_val = option_prev_wrap(selected_option.value_map, it)->first;
            }
            prefs.putInt(selected_option.name, new_val);

            settings_vec[settings_menu.m_selected] = joinOptionAndValue(selected_option, new_val);

            settings_menu.draw();
            if (!strcmp(selected_option.name, "Brightness")) {
                Serial.println(new_val);
                applyBrightness();
            }
        }
        else if (keypad.keyPressed('`') || keypad.keyPressed('s')) {
            break;
        }
        vTaskDelay(5);
        
    }

}

uint8_t writeSaveState(Chip8 &chip8) {
    Serial.println("called");
    char save_path[128];
    std::snprintf(save_path, sizeof(save_path), "%s%08" PRIx32, saves_path, rom_crc32);
    SD.remove(save_path);

    File file = SD.open(save_path, FILE_WRITE);
    if (!file) {
        Serial.println("Failed to open file");
        return 1;
    }
    static Chip8State state;
    chip8.write_save_state(state);
    size_t written = file.write(reinterpret_cast<uint8_t *>(&state), sizeof(Chip8State));
    file.close();
    return 0;
};

uint8_t loadSaveState(Chip8 &chip8) {
    char save_path[128];
    std::snprintf(save_path, sizeof(save_path), "%s%08" PRIx32, saves_path, rom_crc32);
    size_t expected_size = sizeof(Chip8State);
    if (SD.exists(save_path)) {
        
        File f = SD.open(save_path, FILE_READ);
        if (!f) {
            Serial.println(F("Failed to open file"));
            return 1;
        }

        if (f.size() != expected_size) {
            Serial.print(F("Size mismatch. File: "));
            Serial.print(f.size());
            Serial.print(F(" Buffer: "));
            Serial.println(expected_size);
            f.close();
            return 1;
        }
        Chip8State state;
        size_t bytesRead = f.read(reinterpret_cast<uint8_t *>(&state), expected_size);   // returns number of bytes actually read
        f.close();

        if (bytesRead != expected_size) {
            Serial.println(F("Short read"));
            return 1;
        }

        chip8.read_save_state(state);
        return 0;
    } else {
        return 2;
    }
};

int gameSelectionMenu(int default_game = 0) {
    auto lDrawIcons = [&]() {
        const int margin = 2;
        const int w = 10;
        drawBatteryIcon(tft, tft.width() - w*2 - margin, margin, w*2, 14, getBatteryPercentage(), TFT_DARKGREEN);
        if (sd_available) {
            // SD card icon at top left corner
            drawSdCard(tft, tft.width() - w*3 - margin*3, margin, w, TFT_WHITE);
        }
    };

    std::vector<std::string> menu_options;
    menu_options.reserve(ROM_NAMES.size()+1);
    if (sd_available) {
        menu_options.push_back("Load from SD card...");
    }
    menu_options.insert(menu_options.end(), ROM_NAMES.begin(), ROM_NAMES.end());
    TFTMenu tft_menu(tft, menu_options);

    tft_menu.m_selected = default_game;
    tft_menu.set_title("CHIP-8 EMULATOR");
    tft_menu.draw_title();
    tft_menu.draw();
    lDrawIcons();

    while (true) {
        keypad.updateKeyStatus();
        if(keypad.keyPressed('.')) {
            if (tft_menu.m_selected < menu_options.size()-1) {++tft_menu.m_selected;}
            else {tft_menu.m_selected = 0;}
            tft_menu.draw();
        } else if (keypad.keyPressed(';')) {
            if (tft_menu.m_selected > 0) {--tft_menu.m_selected;}
            else {tft_menu.m_selected = menu_options.size()-1;}
            tft_menu.draw();
            
        } else if (keypad.keyPressed('s') || keypad.keyPressed('`')) {
            settingsMenu();
            tft_menu.draw_title();
            tft_menu.draw();
            lDrawIcons();
        }
        else if (keypad.keyPressed(KEY_ENTER)) {
            break;
        }
        vTaskDelay(5);
        

        
    }

    return tft_menu.m_selected;
}

struct RomData {
    uint8_t* data;
    size_t size;
};

RomData getRomData(int selected_idx) {
    auto lDrawLoadingMessageBox = [&] () {
        messageBoxDraw(tft, -15, "Starting", "game...", TFT_WHITE,
                           TFT_WHITE, 3, 3, 8);
    };
    if (sd_available && selected_idx == 0) {
        char outPath[256] {};
        size_t outLen = 0;
        while (!outLen) {
            filePicker(tft, outPath, 256);
            tft.setTextSize(1);
            if (!strcmp(outPath, "")) {
                break;
            }
            File file = SD.open(outPath, FILE_READ);
            if (!file) {
                messageBoxDraw(tft, -15, "Could not open", outPath, TFT_WHITE,
                            TFT_WHITE, 2, 2, 4);
                delay(2500);
                continue;
            }

            size_t fileSize = file.size();
            if (fileSize > MAX_ROM_SIZE) {
                std::string second_line = std::to_string(fileSize) + "B (" + std::to_string(MAX_ROM_SIZE) + "B max)";
                messageBoxDraw(tft, -15, "Rom too large:", second_line.c_str(), TFT_WHITE,
                            TFT_WHITE, 2, 2, 4);
                file.close();
                delay(2500);
                continue;
            }
            outLen = file.read(sd_rom_buffer, fileSize);
            file.close();
        }
        
        
        lDrawLoadingMessageBox();
        return {sd_rom_buffer, outLen};
    }
    if (sd_available) {
        --selected_idx;
    }
    lDrawLoadingMessageBox();
    return {(uint8_t*) ROMS_DATA[selected_idx].data(), ROMS_DATA[selected_idx].size()};
}

int startEmulator(uint8_t* rom_data, const ulong rom_size)
{
    Chip8 chip8;
    if (!chip8.load_rom(rom_data, rom_size)) 
    {
        Serial.println("ROM could not be loaded. Check rom size\n");
        return 1;
    }
    chip8.seed_prng();
    
    bool trace_mode = false, profiling_mode = false, audio_on = false;
    bool i_quirk = prefs.getInt("Memory quirk"), s_quirk = prefs.getInt("Shift quirk"), wrap_sprites = prefs.getInt("Wrap sprites"), fast_forward = prefs.getInt("Turbo");
    int scale = prefs.getInt("Scale", 3), audio_vol = prefs.getInt("Volume", 0xAF), audio_wf = prefs.getInt("Audio waveform", 1);

    if (audio_vol > 0x00)
    {
        audio_on = true;
        emulator_audio.setMute(false);
        emulator_audio.setVolume(audio_vol);
    }

    emulator_audio.setWaveform((Waveform) audio_wf);

    bool fullscreen = scale == 4;
    
    bool screen_has_been_cleared = false;
    uint16_t iter_count = 0;
    int fb_w, fb_h;
    if (fullscreen) {
        fb_w = FULLSCREEN_W;
        fb_h = FULLSCREEN_H;
    } else {
        fb_w = 64 * scale;
        fb_h = 32 * scale;
    }
    const int x_offset = {fullscreen? 0 : tft.width()/2-fb_w/2};
    const int y_offset = tft.height()/2-fb_h/2;

    while (true)
    {
        ulong cycle_start = micros();
        if(chip8.single_cycle(trace_mode, audio_on, emulator_audio, s_quirk, i_quirk, wrap_sprites)) {
            Serial.print("Failed to execute last instruction. Exiting...\n");
            return 1;
        }
        ulong cpu_us = micros();
        keypad.updateKeyStatus();

             

        if (keypad.keyPressed('p')) {
            chip8.set_paused(!chip8.get_paused());
            if (chip8.get_paused()) {
                emulator_audio.stop();
                showPausedScreen(tft);
            } else {
                chip8.set_draw_flag(1);
            }
        }

        else if (keypad.keyPressed('`')) {
            emulator_audio.stop();
            goto quit_emulator;
            
        }
        else if (keypad.keyPressed('=') && sd_available) {
            chip8.set_draw_flag(1);
            emulator_audio.stop();
            if (writeSaveState(chip8)) {
                messageBoxDraw(tft, -15, "Could not write", "save state.", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
                delay(2000);
            } else {
                messageBoxDraw(tft, -15, "Save state", "written.", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
                delay(1000);
            }
        }
        else if (keypad.keyPressed('-') && sd_available) {
            chip8.set_draw_flag(1);
            emulator_audio.stop();
            uint8_t result = loadSaveState(chip8);
            if (result == 1) {
                messageBoxDraw(tft, -15, "Failed to read", "save state.", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
                delay(2000);
            } else if (result == 0) {
                messageBoxDraw(tft, -15, "Save state", "loaded.", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
                delay(1000);
            } else if (result == 2) {
                messageBoxDraw(tft, -15, "No save state", "to load.", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
                delay(1000);
            }
        }
        for (auto& [keypad_key, chip8_key]: CHIP8_KEYMAP) {
            chip8.set_keypad_value(chip8_key, keypad.getKey(keypad_key));
        }
                    
        ulong keypad_scan_us = micros();
      
        ulong push_us = 0, scale_us = 0;
        if (chip8.get_draw_flag())
        {
            if (!screen_has_been_cleared) {
                tft.fillScreen(TFT_BLACK);
                screen_has_been_cleared = 1;
            }
            
            
            bool* raw_pixels = chip8.get_display_buffer();
            

            if (fullscreen) {
                for (int dy = 0; dy < fb_h; ++dy) {
                    int sy = (dy * 32) / FULLSCREEN_H;
                    const bool* srcRow = raw_pixels + sy * 64;
                    uint16_t* dstRow = framebuffer + dy * fb_w;
                    for (int dx = 0; dx < fb_w; ++dx) {
                        dstRow[dx] = srcRow[(dx * 64) / FULLSCREEN_W] ? TFT_WHITE : TFT_BLACK;
        
                    }
                }
                
            }
            else {
                for (int y = 0; y < 32; ++y) {
                    for (int x = 0; x < 64; ++x) {
                        uint16_t color = raw_pixels[x + y*64] ? TFT_WHITE : TFT_BLACK;
                        // fill the scale x scale block for this chip8 pixel
                        for (int sy = 0; sy < scale; ++sy) {
                            int row = (y*scale + sy) * fb_w + x*scale;
                            for (int sx = 0; sx < scale; ++sx) {
                                framebuffer[row + sx] = color;
                            }
                        }
                    
                    }
                }

            }
            scale_us = micros();
            tft.waitDMA();
            tft.pushImageDMA(x_offset, y_offset, fb_w, fb_h, framebuffer);
            push_us = micros();
        }

        ++iter_count;
        ulong total_us = micros() - cycle_start;
        
        
        if (!(iter_count%4) && profiling_mode && chip8.get_draw_flag()) {
            Serial.printf("\nTotal us: %lu\n", total_us);
            Serial.printf("CPU us: %lu\n", cpu_us - cycle_start);
            Serial.printf("Keypad scan us: %lu\n", keypad_scan_us - cpu_us);
            Serial.printf("Display scale us: %lu\n", scale_us-keypad_scan_us);
            Serial.printf("Display SPI push us: %lu\n", push_us-scale_us);
        }
        if (!fast_forward&&total_us < 1500) {
            
            delayMicroseconds(1500-(total_us));
        } 
        if (chip8.get_draw_flag()) chip8.set_draw_flag(false);


    }
    quit_emulator: ;
    emulator_audio.setMute(true);
    return 0;
}


void setup() {
    Serial.begin(115200);
    prefs.begin("chip-8");
    Wire.begin(KEYPAD_SDA, KEYPAD_SCL, 400000);
    emulator_audio.begin(&Wire);
    if (keypad.begin(Wire)) {
        Serial.println("Couldn't communicate with keypad.");
        while (1);
    }
    

    tft.init();
    tft.initDMA();
    
    tft.setRotation(1); // Landscape orientation
    tft.fillScreen(TFT_BLACK);
    SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
    tft.setCursor(4, tft.height()-tft.fontHeight()-4);
    tft.print("chip-8-cardputeradv " SHORT_VERSION);
    messageBoxDraw(tft, -15, "Initializing", "SD card...", TFT_WHITE,
            TFT_WHITE, 2, 2, 4);
    if (!SD.begin(SD_SPI_CS_PIN, SPI, 25000000)) {
        Serial.println("Card failed, or not present");
    } else {
        Serial.printf("SD size: %llu MB\n", SD.cardSize() / (1024 * 1024));
        sd_available = true;
    }
    if (!SD.exists(saves_path)) {
        if (!SD.mkdir(saves_path)) {
            Serial.println("Failed to create folder.");
            sd_available = false;
        }
    }
    applyBrightness();
}

void loop() {
    static int selected_game = 0;
    selected_game = gameSelectionMenu(selected_game);
    
    RomData rom_data = getRomData(selected_game);
    if (rom_data.data != NULL && rom_data.size > 0) {
        rom_crc32 = crc32_bitwise(rom_data.data, rom_data.size);
        startEmulator(rom_data.data, rom_data.size);
    } 
}

