#pragma once

#include <array>
#include <string>

#include "BreakoutGame.h"
#include "ECS/Entity.h"
#include "ECS/System/ISystem.h"

/// @brief 把 GLFW 输入喂给纯 C++ BreakoutGame，并把一帧快照同步到精灵/Transform 与窗口标题。
///
/// 玩法规则全部在 BreakoutGame；这里只有按键映射、显示同步和标题文本。
class BreakoutSystem final : public Bamboo::ISystem
{
public:
    BreakoutSystem(const std::array<Bamboo::Entity, BreakoutRules::BrickCapacity> &bricks,
                   Bamboo::Entity paddle,
                   Bamboo::Entity ball);

    void Update(Bamboo::SystemContext &context, float deltaTime) override;

private:
    void ApplySnapshot(const BreakoutSnapshot &snapshot);
    void UpdateWindowTitle(const BreakoutSnapshot &snapshot);

    BreakoutGame m_Game;
    std::array<Bamboo::Entity, BreakoutRules::BrickCapacity> m_Bricks;
    Bamboo::Entity m_Paddle;
    Bamboo::Entity m_Ball;
    std::string m_LastTitle;
};
