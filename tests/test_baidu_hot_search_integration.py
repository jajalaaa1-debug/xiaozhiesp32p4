from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]


def read(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8")


def test_baidu_hot_search_panel_is_wired():
    kconfig = read("main/Kconfig.projbuild")
    cmake = read("main/CMakeLists.txt")
    app_cc = read("main/application.cc")
    board_config = read("main/boards/huiqin/esp32-p4-cb/config.json")
    display_h = read("main/display/display.h")
    lcd_h = read("main/display/lcd_display.h")
    lcd_cc = read("main/display/lcd_display.cc")

    assert "XIAOZHI_ENABLE_BAIDU_HOT_SEARCH_PANEL" in kconfig
    assert "XIAOZHI_BAIDU_HOT_SEARCH_URL" in kconfig
    assert "https://top.baidu.com/api/board?platform=wise&tab=realtime" in kconfig
    assert "CONFIG_XIAOZHI_ENABLE_BAIDU_HOT_SEARCH_PANEL=y" in board_config
    assert "CONFIG_XIAOZHI_BAIDU_HOT_SEARCH_URL=\\\"https://top.baidu.com/api/board?platform=wise&tab=realtime\\\"" in board_config
    assert "baidu_hot_search_service.cc" in cmake
    assert '#include "baidu_hot_search_service.h"' in app_cc
    assert "BaiduHotSearchService::GetInstance().Start()" in app_cc
    assert "SetBaiduHotSearch" in display_h
    assert "SetBaiduHotSearch" in lcd_h
    assert "baidu_hot_search_panel_" in lcd_h
    assert "百度热搜" in lcd_cc


def test_lcd_dashboard_uses_four_quadrants():
    lcd_cc = read("main/display/lcd_display.cc")
    lcd_h = read("main/display/lcd_display.h")

    assert "weather_panel_" in lcd_h
    assert "dashboard_text_font_" in lcd_h
    assert "CreateDashboardQuadrant(screen, lvgl_theme, 0, 0, \"监视器\")" in lcd_cc
    assert "CreateDashboardQuadrant(screen, lvgl_theme, 0, 1, \"小智\")" in lcd_cc
    assert "CreateDashboardQuadrant(screen, lvgl_theme, 1, 0, \"天气\")" in lcd_cc
    assert "CreateDashboardQuadrant(screen, lvgl_theme, 1, 1, \"百度热搜\")" in lcd_cc
    assert "lv_obj_set_style_text_font(baidu_hot_search_panel_, dashboard_text_font_, 0)" in lcd_cc
    assert "lv_obj_set_style_text_font(weather_panel_, dashboard_text_font_, 0)" in lcd_cc
    assert "dashboard_text_font_ = text_font" in lcd_cc
    assert "LV_FONT_DECLARE(font_puhui" not in lcd_cc
    assert "lv_obj_set_style_text_font(title_label, dashboard_text_font_, 0)" not in lcd_cc
    huiqin_block = re.search(
        r"elseif\(CONFIG_BOARD_TYPE_HUIQIN_ESP32_P4_CB_7\)(.*?)elseif",
        read("main/CMakeLists.txt"),
        re.S,
    ).group(1)
    assert "set(BUILTIN_TEXT_FONT font_puhui_basic_16_4)" in huiqin_block
    assert "set(BUILTIN_ICON_FONT font_awesome_16_4)" in huiqin_block


def test_xiaozhi_status_stays_in_xiaozhi_quadrant():
    lcd_cc = read("main/display/lcd_display.cc")

    assert "top_bar_ = lv_obj_create(emoji_box_)" in lcd_cc
    assert "status_bar_ = lv_obj_create(emoji_box_)" in lcd_cc
    assert "top_bar_ = lv_obj_create(weather_panel_)" not in lcd_cc
    assert "status_bar_ = lv_obj_create(weather_panel_)" not in lcd_cc


def test_weather_panel_is_wired():
    kconfig = read("main/Kconfig.projbuild")
    cmake = read("main/CMakeLists.txt")
    app_cc = read("main/application.cc")
    board_config = read("main/boards/huiqin/esp32-p4-cb/config.json")
    display_h = read("main/display/display.h")
    lcd_h = read("main/display/lcd_display.h")
    lcd_cc = read("main/display/lcd_display.cc")

    assert "XIAOZHI_ENABLE_WEATHER_PANEL" in kconfig
    assert "XIAOZHI_WEATHER_URL" in kconfig
    assert "https://api.open-meteo.com/v1/forecast" in kconfig
    assert "CONFIG_XIAOZHI_ENABLE_WEATHER_PANEL=y" in board_config
    assert "weather_service.cc" in cmake
    assert '#include "weather_service.h"' in app_cc
    assert "WeatherService::GetInstance().Start()" in app_cc
    assert "SetWeather" in display_h
    assert "SetWeather" in lcd_h
    assert "weather_lines_" in lcd_h
    assert "lv_label_set_text(weather_lines_, line.c_str())" in lcd_cc


def test_face_wake_can_reuse_open_audio_channel():
    app_cc = read("main/application.cc")

    assert "state != kDeviceStateConnecting && !(state == kDeviceStateIdle && protocol_->IsAudioChannelOpened())" in app_cc
    assert "app.WakeWordInvoke(\"你好小智\")" in read("main/offline_face_service.cc")
