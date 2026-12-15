/**
 * @file app_template.cpp
 * @author Forairaaaaa
 * @brief
 * @version 0.1
 * @date <date></date>
 *
 * @copyright Copyright (c) 2024
 *
 */
#include "app_template.h"
#include <hal/hal.h>
#include <mooncake.h>
#include <diagnostics.h>

using namespace mooncake;

AppTemplate::AppTemplate()
{
    // 配置 App 信息
    setAppInfo().name = "AppTemplate";
}

void AppTemplate::onCreate()
{
    APP_LOGI(getAppInfo().name.c_str(), "on create");

    // 打开自己
    open();
}

void AppTemplate::onOpen()
{
    APP_LOGI(getAppInfo().name.c_str(), "on open");
}

void AppTemplate::onRunning()
{
}

void AppTemplate::onClose()
{
    APP_LOGI(getAppInfo().name.c_str(), "on close");
}
