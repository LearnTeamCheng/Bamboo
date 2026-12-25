#include "BreakoutSystem.h"

#include <GLFW/glfw3.h>

#include <cstdint>
#include <format>
#include <string>

#include "Core/Input.h"
#include "Core/KeyCodes.h"
#include "ECS/Component/SpriteRendererComponent.h"
#include "ECS/Component/TransformComponent.h"
#include "Game/Application.h"
#include "Game/Window.h"

// KeyCodes.h 必须与 GLFW 的实际键值一致，否则 Input::IsKeyPressed 会查询错键。
static_assert(Bamboo::Key::Space == GLFW_KEY_SPACE);
static_assert(Bamboo::Key::Left == GLFW_KEY_LEFT);
static_assert(Bamboo::Key::Right == GLFW_KEY_RIGHT);
static_assert(Bamboo::Key::R == GLFW_KEY_R);

namespace
{
    using Bamboo::Color;

    Color BrickColor(int row)
    {
        switch (row)
        {
        case 0: return Color(0.93f, 0.30f, 0.34f);
        case 1: return Color(0.98f, 0.58f, 0.22f);
        case 2: return Color(0.98f, 0.82f, 0.28f);
        case 3: return Color(0.36f, 0.82f, 0.48f);
        case 4: return Color(0.30f, 0.68f, 0.95f);
        default: return Color(0.72f, 0.76f, 0.86f);
        }
    }

    Color PaddleColor(BreakoutPhase phase)
    {
        switch (phase)
        {
        case BreakoutPhase::Ready: return Color(0.35f, 0.80f, 0.95f);
        case BreakoutPhase::Playing: return Color(0.92f, 0.94f, 0.98f);
        case BreakoutPhase::Won: return Color(0.35f, 0.88f, 0.45f);
        case BreakoutPhase::Lost: return Color(0.90f, 0.30f, 0.30f);
        default: return Color::White;
        }
    }

    Color BallColor(BreakoutPhase phase)
    {
        switch (phase)
        {
        case BreakoutPhase::Ready: return Color(1.0f, 1.0f, 1.0f);
        case BreakoutPhase::Playing: return Color(1.0f, 0.86f, 0.28f);
        case BreakoutPhase::Won: return Color(0.45f, 1.0f, 0.55f);
        case BreakoutPhase::Lost: return Color(1.0f, 0.45f, 0.35f);
        default: return Color::White;
        }
    }

    constexpr const char *PhaseLabel(BreakoutPhase phase)
    {
        switch (phase)
        {
        case BreakoutPhase::Ready: return "READY";
        case BreakoutPhase::Playing: return "PLAYING";
        case BreakoutPhase::Won: return "YOU WIN";
        case BreakoutPhase::Lost: return "GAME OVER";
        default: return "UNKNOWN";
        }
    }

    /// @brief 只做 GLFW 键位到规则输入位的映射；Space/R 的按下边沿由 BreakoutGame 判断。
    std::uint32_t ReadInputMask()
    {
        std::uint32_t mask = 0;
        if (Bamboo::Input::IsKeyPressed(Bamboo::Key::A) || Bamboo::Input::IsKeyPressed(Bamboo::Key::Left))
            mask |= BreakoutInput::Left;
        if (Bamboo::Input::IsKeyPressed(Bamboo::Key::D) || Bamboo::Input::IsKeyPressed(Bamboo::Key::Right))
            mask |= BreakoutInput::Right;
        if (Bamboo::Input::IsKeyPressed(Bamboo::Key::Space))
            mask |= BreakoutInput::Serve;
        if (Bamboo::Input::IsKeyPressed(Bamboo::Key::R))
            mask |= BreakoutInput::Restart;
        return mask;
    }

    GLFWwindow *GetNativeWindow()
    {
        auto *application = Bamboo::Application::GetInstance();
        if (!application || !application->GetWindow()) return nullptr;
        return static_cast<GLFWwindow *>(application->GetWindow()->GetNativeWindow());
    }
}

BreakoutSystem::BreakoutSystem(const std::array<Bamboo::Entity, BreakoutRules::BrickCapacity> &bricks,
                               Bamboo::Entity paddle,
                               Bamboo::Entity ball)
    : m_Bricks(bricks), m_Paddle(paddle), m_Ball(ball)
{
}

void BreakoutSystem::Update(Bamboo::SystemContext & /*context*/, float deltaTime)
{
    m_Game.Tick(deltaTime, ReadInputMask());
    const BreakoutSnapshot snapshot = m_Game.Snapshot();
    ApplySnapshot(snapshot);
    UpdateWindowTitle(snapshot);
}

void BreakoutSystem::ApplySnapshot(const BreakoutSnapshot &snapshot)
{
    if (auto *transform = m_Paddle.TryGetComponent<Bamboo::TransformComponent>())
    {
        transform->position = { snapshot.paddleX, BreakoutRules::PaddleY, 0.0f };
    }
    if (auto *sprite = m_Paddle.TryGetComponent<Bamboo::SpriteRendererComponent>())
    {
        sprite->size = { BreakoutRules::PaddleHalfWidth * 2.0f, BreakoutRules::PaddleHalfHeight * 2.0f };
        sprite->color = PaddleColor(snapshot.phase);
        sprite->visible = true;
    }

    if (auto *transform = m_Ball.TryGetComponent<Bamboo::TransformComponent>())
    {
        transform->position = { snapshot.ballX, snapshot.ballY, 0.0f };
    }
    if (auto *sprite = m_Ball.TryGetComponent<Bamboo::SpriteRendererComponent>())
    {
        sprite->size = { BreakoutRules::BallRadius * 2.0f, BreakoutRules::BallRadius * 2.0f };
        sprite->color = BallColor(snapshot.phase);
        sprite->visible = true;
    }

    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        if (auto *transform = m_Bricks[i].TryGetComponent<Bamboo::TransformComponent>())
        {
            transform->position = { snapshot.bricks[i].centerX, snapshot.bricks[i].centerY, 0.0f };
        }
        if (auto *sprite = m_Bricks[i].TryGetComponent<Bamboo::SpriteRendererComponent>())
        {
            sprite->size = { BreakoutRules::BrickHalfWidth * 2.0f, BreakoutRules::BrickHalfHeight * 2.0f };
            sprite->color = BrickColor(snapshot.bricks[i].row);
            sprite->visible = snapshot.bricks[i].alive;
        }
    }
}

void BreakoutSystem::UpdateWindowTitle(const BreakoutSnapshot &snapshot)
{
    std::string title;
    switch (snapshot.phase)
    {
    case BreakoutPhase::Ready:
        title = std::format("Bamboo Breakout | READY - press Space to serve | A/D or Left/Right: move | R: restart | Lives {} | Score {} | Bricks {}",
                            snapshot.lives, snapshot.score, snapshot.bricksRemaining);
        break;
    case BreakoutPhase::Playing:
        title = std::format("Bamboo Breakout | PLAYING | A/D or Left/Right: move | R: restart | Lives {} | Score {} | Bricks {}",
                            snapshot.lives, snapshot.score, snapshot.bricksRemaining);
        break;
    case BreakoutPhase::Won:
        title = std::format("Bamboo Breakout | YOU WIN! Score {} | Space or R: play again | Lives {}",
                            snapshot.score, snapshot.lives);
        break;
    case BreakoutPhase::Lost:
        title = std::format("Bamboo Breakout | GAME OVER - Score {} | Space or R: play again",
                            snapshot.score);
        break;
    default:
        title = std::format("Bamboo Breakout | {}", PhaseLabel(snapshot.phase));
        break;
    }

    if (title == m_LastTitle) return;
    m_LastTitle = title;
    if (GLFWwindow *window = GetNativeWindow())
    {
        glfwSetWindowTitle(window, title.c_str());
    }
}
