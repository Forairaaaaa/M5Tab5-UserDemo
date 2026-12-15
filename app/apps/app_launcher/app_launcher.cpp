/*
 * SPDX-FileCopyrightText: 2025 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "app_launcher.h"
#include <hal/hal.h>
#include <mooncake.h>
#include <diagnostics.h>
#include <smooth_lvgl.hpp>
#include <assets/assets.h>

using namespace mooncake;

AppLauncher::AppLauncher()
{
    setAppInfo().name = "AppLauncher";
}

void AppLauncher::onCreate()
{
    APP_LOGI(getAppInfo().name.c_str(), "on create");

    open();
}

void AppLauncher::onOpen()
{
    APP_LOGI(getAppInfo().name.c_str(), "on open");

    _view = std::make_unique<launcher_view::LauncherView>();
    _view->init();
}

void AppLauncher::onRunning()
{
    _view->update();
}

void AppLauncher::onClose()
{
    APP_LOGI(getAppInfo().name.c_str(), "on close");

    _view.reset();
}
