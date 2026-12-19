
#include <Arduino.h>
#include <SD.h>
#include "lgfx_conf.h"
#include "marquee.h"
#include "file_picker.h"
#include "UI.h"
#include "keypad.h"

bool isCH8File(const String& name)
{
    const int dot = name.lastIndexOf('.');
    if (dot < 0) {
        return false;
    }
    String ext = name.substring(dot + 1);
    ext.toLowerCase();
    return ext == "ch8";
}

// Based on Mr-Paul's Cardputer Gameboy emulator SD file picker (https://github.com/Mr-PauI/Gameboy-Enhanced-Firmware-m5stack-cardputer-)
void drawPicker(LGFX& tft, const String& dir, const std::vector<String>& names,
                const std::vector<bool>& isDir, int selected,
                Marquee& marquee)
{
    

    tft.fillRect(0, 0, tft.width(), tft.height(), TFT_BLACK);

    tft.fillRect(0, 0, tft.width(), 10, TFT_DARKGREEN);
    tft.setTextSize(1);
    const char* title_text = "  /\\ \\/ TO NAVIGATE | ENTER TO LOAD";
    tft.setTextColor(TFT_BLACK);
    tft.drawString(title_text, 3, 0);
    tft.setTextColor(TFT_WHITE);
    tft.drawString(title_text, 4, 1);
    tft.drawFastHLine(0, 11, tft.width(), TFT_WHITE);


    const int height = tft.height();
    const int count  = static_cast<int>(names.size());

    auto drawItem = [&](int index, int lineOffset) {
        if (index < 0 || index >= count) {
            return;
        }
        const bool directory = isDir[index];
        const bool highlight = (lineOffset == 0);
        const int fontSize = highlight ? 0x3c : 0x60;
        tft.setTextSize(static_cast<int>(tft.height()/fontSize));
        const int w = tft.textWidth(names[index].c_str());
        const int h = tft.fontHeight();
        const int y = (lineOffset == 0)
                          ? height / 2 - h / 2
                          : height / 2 - h / 2 + lineOffset * h;
        if (highlight) {
            // Long selected names start at their left-most position and then
            // scroll in the idle loop (see marqueeStep).
            marqueeReset(tft, marquee, w);
            tft.fillRect(0, y - 2, tft.width(), h + 4,
                       0x1082);
        }
        uint16_t color;
        if (highlight) {
            color = directory ? TFT_YELLOW : TFT_WHITE;
        } else {
            color = directory ? 0xAD40 : 0xAD55;
        }
        tft.setTextColor(color);
        tft.drawString(names[index].c_str(),
                     kTextLeft + (highlight ? marquee.scroll : 0), y);
    };

    // The picker is a five-entry carousel: +/-1 sit three text lines from the
    // centre and +/-2 sit five lines out.
    drawItem(selected - 2, -5);
    drawItem(selected + 2, +5);
    drawItem(selected + 3, +7);
    drawItem(selected - 1, -3);
    drawItem(selected + 1, +3);
    drawItem(selected, 0);
}

void filePicker(LGFX& tft, char* out, size_t outSize, const char* start_dir)
{
    static String currentDir = start_dir;
    tft.setFont(&fonts::Font0);
    int selected = 0;
    static bool show_all_files = false;
    keypad.resetKeyStateChangedAll();
    while (true) {
        std::vector<String> names;
        std::vector<bool> isDir;

        File dir = SD.open(currentDir);
        if (!dir) {
            messageBoxDraw(tft, -15, "SD Card has no", "Directory/Filename", TFT_WHITE,
                           TFT_WHITE, 2, 2, 4);
            delay(1000);
            strncpy(out, "/", outSize);
            return;
        }

        File entry = dir.openNextFile();
        while (entry) {
            String name = entry.name();
            // Some cores return the full path; keep only the leaf name.
            const int slash = name.lastIndexOf('/');
            if (slash >= 0) {
                name = name.substring(slash + 1);
            }

            if (name != "System Volume Information" &&
                names.size() < static_cast<size_t>(kMaxFiles)) {
                if (entry.isDirectory()) {
                    names.push_back(name);
                    isDir.push_back(true);
                } else if (isCH8File(name) || show_all_files) {
                    names.push_back(name);
                    isDir.push_back(false);
                }
            }
            entry.close();
            entry = dir.openNextFile();
        }
        dir.close();

        // Directories first, then case-insensitive name order.
        std::vector<int> order(names.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = static_cast<int>(i);
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            if (isDir[a] != isDir[b]) return isDir[a] > isDir[b];
            return strcasecmp(names[a].c_str(), names[b].c_str()) < 0;
        });

        std::vector<String> sortedNames;
        std::vector<bool> sortedDirs;
        for (int i : order) {
            sortedNames.push_back(names[i]);
            sortedDirs.push_back(isDir[i]);
        }
        names.swap(sortedNames);
        isDir.swap(sortedDirs);

        // Allow navigating back to the parent directory.
        if (currentDir != "/") {
            names.insert(names.begin(), "..");
            isDir.insert(isDir.begin(), true);
        }

        if (names.empty()) {
            messageBoxDraw(tft, -15, "SD Card has no", ".ch8 files", TFT_WHITE,
                           TFT_WHITE, 3, 3, 4);
            delay(1000);
            strncpy(out, "/", outSize);
            return;
        }


        Marquee pickerMarquee;
        auto lDrawPicker = [&]() {
            if (selected < 0) selected = static_cast<int>(names.size()) - 1;
            if (selected >= static_cast<int>(names.size())) selected = 0;
            drawPicker(tft, currentDir, names, isDir, selected, pickerMarquee);
        };
        lDrawPicker();
        bool done = false;
        
        auto lParentDirectory = [&]() {
            const int slash = currentDir.lastIndexOf('/');
            currentDir = (slash <= 0) ? "/" : currentDir.substring(0, slash);
        };

        while (!done) {
            keypad.updateKeyStatus();
            if (!keypad.anyKey()) {
                // Animate a long selected name while the picker is idle.
                marqueeStep(tft, pickerMarquee, names[selected].c_str(),
                            isDir[selected] ? TFT_YELLOW : TFT_WHITE);
                continue;
            }
            else {
                if (keypad.keyPressed(KEY_ENTER)) {
                    if (isDir[selected]) {
                        if (names[selected] == "..") {
                            lParentDirectory();
                        } else {
                            if (!currentDir.endsWith("/")) currentDir += "/";
                            currentDir += names[selected];
                        }
                        selected = 0;
                    } else {
                        if (currentDir == "/") {
                            snprintf(out, outSize, "/%s", names[selected].c_str());
                        } else {
                            snprintf(out, outSize, "%s/%s", currentDir.c_str(),
                                    names[selected].c_str());
                        }
                        return;
                    }
                    done = true;
                    continue;
                }
                if (keypad.keyPressed(KEY_OPT)) {
                    show_all_files = !show_all_files;
                    done = true;
                    continue;
                }
                if (keypad.keyPressed('`')) {
                    if (currentDir != "/") {
                        lParentDirectory();
                        done = true;
                        continue;

                    } else {
                        strncpy(out, "", outSize);
                        return;

                    }
                }

                if (keypad.keyPressed(';')) {
                    selected--;
                    //delay(kDelayKeyRepeatUs / 1000);
                    lDrawPicker();
                }
                if (keypad.keyPressed('.')) {
                    selected++;
                    //delay(kDelayKeyRepeatUs / 1000);
                    lDrawPicker();
                }
            }
            vTaskDelay(5);
        }
    }
}