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

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

const uint8_t BUZZER_VOL = 0x9F;
const int BUZZER_FREQ = 440;
const int FULLSCREEN_W = 240;
const int FULLSCREEN_H = 120;
const int MENU_OPTION_MAX_CHARACTERS = 21;
const char VERSION_STRING[] = "Version       0.8-adv";
static bool sd_available = false;
static const int MAX_SCALE = 4;
static uint16_t framebuffer[64*MAX_SCALE * 32*MAX_SCALE];
#define MAX_ROM_SIZE 3584
static uint8_t sd_rom_buffer[MAX_ROM_SIZE];
static LGFX tft;

static Preferences prefs;
static ToneGenerator emulator_audio(BUZZER_FREQ, BUZZER_VOL);
CardputerAdvKeypad keypad;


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
        if (value > settings_arr.at(i).max_value || value < settings_arr.at(i).min_value)
        {
            Serial.print("WARN: The value of preference \"");
            Serial.print(settings_arr.at(i).name);
            Serial.println("\" is out of range and will be reset.");
            value = settings_arr.at(i).default_value;
            prefs.putInt(settings_arr.at(i).name, value);
        }
        if (settings_arr.at(i).value_map != nullptr) {
            if (settings_arr.at(i).value_map->find(value) == settings_arr.at(i).value_map->end()) {
                Serial.print("WARN: The value of preference \"");
                Serial.print(settings_arr.at(i).name);
                Serial.println("\" is invalid and will be reset.");
                value = settings_arr.at(i).default_value;
                prefs.putInt(settings_arr.at(i).name, value);
            }
        }
        settings_vec.push_back(joinOptionAndValue(settings_arr.at(i), value));
            
    }
    settings_vec.push_back(VERSION_STRING);
    TFTMenu settings_menu(tft, settings_vec);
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
            if (keypad.getKey('/'))
                new_val = { prev_val < selected_option.max_value ? prev_val + selected_option.step :  selected_option.min_value};
            else
                new_val = { prev_val > selected_option.min_value ? prev_val - selected_option.step  : selected_option.max_value};

            prefs.putInt(selected_option.name, new_val);

            settings_vec[settings_menu.m_selected] = joinOptionAndValue(selected_option, new_val);

            settings_menu.draw();
        }
        else if (keypad.keyPressed('`') || keypad.keyPressed('s')) {
            break;
        }
        
        
    }

}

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
    
    bool trace_mode = false, debug_mode = false, audio_on = false;
    bool i_quirk = prefs.getInt("Memory quirk"), s_quirk = prefs.getInt("Shift quirk"), fast_forward = prefs.getInt("Turbo");
    int scale = prefs.getInt("Scale", 3), audio_vol = prefs.getInt("Volume", 0xAF), audio_wf = prefs.getInt("Audio waveform", 1);

    if (audio_vol > 0x7F)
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
    ulong start = micros();

    while (true)
    {

        if(chip8.single_cycle(trace_mode, audio_on, emulator_audio, s_quirk, i_quirk)) {
            Serial.print("Failed to execute last instruction. Exiting...\n");
            return 1;
        }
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
        for (auto& [keypad_key, chip8_key]: CHIP8_KEYMAP) {
            chip8.set_keypad_value(chip8_key, keypad.getKey(keypad_key));
        }
                    
        
      
        
        if (chip8.get_draw_flag()||(debug_mode && iter_count%16==0))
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
            tft.waitDMA();
            tft.pushImageDMA(x_offset, y_offset, fb_w, fb_h, framebuffer);
        
        }

        ++iter_count;
        ulong now = micros();
        ulong elapsed = now - start;
        
        
        if (!(iter_count%1024) && debug_mode /*&& chip8.get_draw_flag()*/) {
            Serial.printf("us per cycle: %lu\n", elapsed);
        }
        if (!fast_forward&&elapsed < 1500) {
            
            delayMicroseconds(1500-(elapsed));
        } 
        if (chip8.get_draw_flag()) chip8.set_draw_flag(false);
        start = micros();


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

    if (!SD.begin(SD_SPI_CS_PIN, SPI, 25000000)) {
        Serial.println("Card failed, or not present");
    } else {
        Serial.printf("SD size: %llu MB\n", SD.cardSize() / (1024 * 1024));
        sd_available = true;
    }
}

void loop() {
    int selected_game = gameSelectionMenu(selected_game);
    
    RomData rom_data = getRomData(selected_game);
    if (rom_data.data != NULL && rom_data.size > 0) {
        startEmulator(rom_data.data, rom_data.size);
    } 
}

