#include "tft_menu.h"
#include <string>

TFTMenu::TFTMenu(LGFX& tft, const std::vector<std::string>& items) : m_tft(tft), m_items(items)
{

}

void TFTMenu::draw_title() {
    m_tft.unloadFont();
    m_tft.setFont(m_title_font);
    m_tft.startWrite();
    m_tft.fillRect(0,0,m_tft.width(), m_title_height, TFT_DARKGREEN);
    m_tft.setCursor(1,0);
    m_tft.setTextColor(TFT_BLACK);
    //m_tft.setTextSize(2);
    m_tft.print(m_title);
    m_tft.setCursor(2,1);
    m_tft.setTextColor(TFT_WHITE);
    m_tft.print(m_title);
    m_tft.endWrite();
}

void TFTMenu::set_title(const char* new_title) {
    m_title = new_title;
}



void TFTMenu::draw()
{    
    m_tft.unloadFont();
    m_tft.setFont(m_items_font);
    int max_chars = (m_tft.width()-1)/m_tft.textWidth("m");
    int y_offset = m_title_height;
    const int max_lines = (m_tft.height()-y_offset)/m_items_font_height;
    m_tft.fillRect(0, y_offset, m_tft.width(), m_tft.height()-y_offset, TFT_BLACK);
    if (m_selected >= max_lines+m_scroll_offset) {
        m_scroll_offset = m_selected-(max_lines-1);
    }
    if (m_selected < m_scroll_offset) {
        m_scroll_offset = m_selected;
    }

    m_tft.setTextWrap(0,0);

    m_tft.startWrite();

    
    for(int i=0; i < m_items.size() && i < max_lines; i++){
        int item_index = i+m_scroll_offset;
    
        if (m_items[item_index].size()>max_chars) {
            Serial.print("String length over ");
            Serial.print(max_chars);
            Serial.println(" char limit.");
        }
        if (item_index == m_selected) {
            m_tft.fillRect(0,y_offset,m_tft.width(), m_items_font_height, 0x1082);
            m_tft.setTextColor(TFT_WHITE);
            m_tft.drawString(m_items[item_index].c_str(), 1, y_offset);
        } else {
            m_tft.setTextColor(TFT_LIGHTGRAY);
            m_tft.drawString(m_items[item_index].c_str(), 1, y_offset);
        }
        y_offset += m_items_font_height;
        
    } 
    if (draw_arrows) {
        int arrow_size = 9;
        int arrow_margin = 4;
        if (m_scroll_offset != 0) {
            drawArrowUp(m_tft, m_tft.width() - arrow_size - arrow_margin - 1, m_title_height + arrow_margin - 1, arrow_size, 0x2104);
            drawArrowUp(m_tft, m_tft.width() - arrow_size - arrow_margin, m_title_height + arrow_margin, arrow_size, TFT_LIGHTGRAY);
        }
        if (m_scroll_offset < m_items.size() - max_lines) {
            drawArrowDown(m_tft, m_tft.width() - arrow_size - arrow_margin - 1, m_tft.height() - arrow_size - arrow_margin - 1, arrow_size, 0x2104);
            drawArrowDown(m_tft, m_tft.width() - arrow_size - arrow_margin, m_tft.height() - arrow_size - arrow_margin, arrow_size , TFT_LIGHTGRAY);
        }
    }
    m_tft.endWrite();

}
