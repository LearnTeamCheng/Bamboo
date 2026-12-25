#pragma once

#include <string>

#include "Game/Application.h"

/// @brief Breakout 可玩切片：创建砖块/球拍/球精灵，并注册纯 C++ 规则驱动的 BreakoutSystem。
class BreakoutApp final : public Bamboo::Application
{
public:
    explicit BreakoutApp(const std::string &appName = "Bamboo Breakout");
    ~BreakoutApp() override;
};
