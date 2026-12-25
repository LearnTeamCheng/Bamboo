#include "BreakoutApp.h"

#include <array>

#include "BreakoutGame.h"
#include "BreakoutSystem.h"
#include "Core/Log.h"
#include "ECS/Component/SpriteRendererComponent.h"
#include "ECS/Component/TransformComponent.h"
#include "ECS/Entity.h"
#include "Scene/Scene.h"

namespace
{
    /// @brief 只创建带白纹理通道的精灵与初始变换；尺寸/位置/颜色/可见性由 BreakoutSystem 每帧按规则快照写入。
    Bamboo::Entity CreateSprite(Bamboo::Scene &scene, const char *name, float x, float y, float width, float height)
    {
        Bamboo::Entity entity = scene.CreateEntity(name);
        auto &sprite = entity.AddComponent<Bamboo::SpriteRendererComponent>();
        sprite.size = { width, height };
        sprite.color = Bamboo::Color::White;
        entity.GetComponent<Bamboo::TransformComponent>().position = { x, y, 0.0f };
        return entity;
    }
}

BreakoutApp::BreakoutApp(const std::string &appName) : Application(appName)
{
    auto scene = GetSceneManager()->GetActiveScene();

    // 初始布局也取自规则类的快照，渲染侧不重复砖块坐标公式。
    BreakoutGame initialGame;
    const BreakoutSnapshot initial = initialGame.Snapshot();

    std::array<Bamboo::Entity, BreakoutRules::BrickCapacity> bricks{};
    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        bricks[i] = CreateSprite(*scene, "Brick",
                                 initial.bricks[i].centerX, initial.bricks[i].centerY,
                                 BreakoutRules::BrickHalfWidth * 2.0f, BreakoutRules::BrickHalfHeight * 2.0f);
    }

    Bamboo::Entity paddle = CreateSprite(*scene, "Paddle", initial.paddleX, BreakoutRules::PaddleY,
                                         BreakoutRules::PaddleHalfWidth * 2.0f, BreakoutRules::PaddleHalfHeight * 2.0f);
    Bamboo::Entity ball = CreateSprite(*scene, "Ball", initial.ballX, initial.ballY,
                                       BreakoutRules::BallRadius * 2.0f, BreakoutRules::BallRadius * 2.0f);

    scene->AddSystem<BreakoutSystem>(bricks, paddle, ball);

    BAMBOO_CORE_INFO("Breakout started ({} bricks, {} lives, arena {}x{}). Controls: A/D or arrows move, Space serve, R restart.",
                     initial.bricksRemaining, initial.lives,
                     BreakoutRules::ArenaHalfWidth * 2.0f, BreakoutRules::ArenaHalfHeight * 2.0f);
}

BreakoutApp::~BreakoutApp() = default;
