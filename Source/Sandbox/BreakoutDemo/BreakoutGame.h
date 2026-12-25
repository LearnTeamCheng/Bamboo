#pragma once

#include <array>
#include <cstdint>

/// @brief 一局 Breakout 的阶段。
enum class BreakoutPhase
{
    Ready = 0,
    Playing = 1,
    Won = 2,
    Lost = 3,
};

/// @brief Tick 的 inputMask 位。BreakoutSystem 负责把 GLFW 键位映射到这里。
namespace BreakoutInput
{
    inline constexpr std::uint32_t Left = 1u << 0;
    inline constexpr std::uint32_t Right = 1u << 1;
    inline constexpr std::uint32_t Serve = 1u << 2;
    inline constexpr std::uint32_t Restart = 1u << 3;
}

/// @brief Breakout 的全部玩法常量；坐标为中心原点、x 向右、y 向上，场地 1280x720。
namespace BreakoutRules
{
    inline constexpr int BrickColumns = 10;
    inline constexpr int BrickRows = 5;
    inline constexpr int BrickCapacity = BrickColumns * BrickRows;

    inline constexpr int StartingLives = 3;
    inline constexpr int PointsPerBrick = 100;

    inline constexpr float ArenaHalfWidth = 640.0f;
    inline constexpr float ArenaHalfHeight = 360.0f;

    inline constexpr float PaddleHalfWidth = 80.0f;
    inline constexpr float PaddleHalfHeight = 12.0f;
    inline constexpr float PaddleY = -300.0f;
    inline constexpr float PaddleSpeed = 720.0f;

    inline constexpr float BallRadius = 10.0f;
    inline constexpr float BallSpeed = 420.0f;
    inline constexpr float Pi = 3.14159265358979323846f;
    inline constexpr float ServeAngleRadians = 25.0f * Pi / 180.0f;
    inline constexpr float MaxBounceAngleRadians = 60.0f * Pi / 180.0f;

    inline constexpr float BrickHalfWidth = 48.0f;
    inline constexpr float BrickHalfHeight = 12.0f;
    inline constexpr float BrickColumnPitch = 104.0f;
    inline constexpr float BrickRowPitch = 32.0f;
    inline constexpr float BrickFirstCenterX = -468.0f;
    inline constexpr float BrickTopCenterY = 224.0f;

    /// @brief 单次 Tick 最多推进的秒数；超出的帧时间被丢弃，避免长卡顿后瞬移。
    inline constexpr float MaxFrameDelta = 0.1f;

    /// @brief 子步频率：每次 Tick 取 ceil(dt * 120) 个子步，球速 420 时单子步位移约 3.5 单位。
    inline constexpr float SubstepRate = 120.0f;
}

struct BreakoutBrickSnapshot
{
    float centerX = 0.0f;
    float centerY = 0.0f;
    bool alive = false;
    int row = 0;

    bool operator==(const BreakoutBrickSnapshot &) const = default;
};

/// @brief 供渲染桥和测试读取的一帧规则状态；几何/砖块位置由规则类拥有，渲染端不复制布局公式。
struct BreakoutSnapshot
{
    BreakoutPhase phase = BreakoutPhase::Ready;
    int lives = 0;
    int score = 0;
    int bricksRemaining = 0;
    int ticks = 0;

    float paddleX = 0.0f;
    float ballX = 0.0f;
    float ballY = 0.0f;
    float ballVelocityX = 0.0f;
    float ballVelocityY = 0.0f;

    std::array<BreakoutBrickSnapshot, BreakoutRules::BrickCapacity> bricks{};

    bool operator==(const BreakoutSnapshot &) const = default;
};

/// @brief 纯 C++ 的 Breakout 权威规则：不依赖 GL/ECS/Input，可独立单测。
///
/// 发球、球拍限位、球运动、墙/拍/砖碰撞、消砖、计分、3 命、Ready/Playing/Won/Lost、重开、
/// 帧时间钳制与子步都在这里；渲染系统只读 Snapshot()。
class BreakoutGame
{
public:
    BreakoutGame();

    /// @brief 完整重开：清空输入边沿历史、分数、砖块、生命、球拍和球。
    void Reset();

    /// @brief 推进一帧。inputMask 是“当前是否按住”的位；Serve/Restart 的按下瞬间在这里检测。
    void Tick(float deltaTime, std::uint32_t inputMask);

    [[nodiscard]] BreakoutSnapshot Snapshot() const;

    /// @brief 仅供测试搭建碰撞场景：直接布置球/球拍位置与速度并进入 Playing。
    void ArrangeBallForTest(float x, float y, float velocityX, float velocityY, float paddleCenterX = 0.0f);

private:
    void ResetBoard();
    void PlaceBallOnPaddle();
    void MovePaddle(float dt, std::uint32_t inputMask);
    void SimulateBall(float dt);
    void StepBall(float dt);
    bool TryBounceOffPaddle();
    void TryHitBrick();
    void LoseBall();

    std::array<float, BreakoutRules::BrickCapacity> m_BrickCenterX{};
    std::array<float, BreakoutRules::BrickCapacity> m_BrickCenterY{};
    std::array<bool, BreakoutRules::BrickCapacity> m_BrickAlive{};

    BreakoutPhase m_Phase = BreakoutPhase::Ready;
    int m_Lives = 0;
    int m_Score = 0;
    int m_BricksRemaining = 0;
    int m_Ticks = 0;
    std::uint32_t m_PreviousInputMask = 0;

    float m_PaddleX = 0.0f;
    float m_BallX = 0.0f;
    float m_BallY = 0.0f;
    float m_BallVelocityX = 0.0f;
    float m_BallVelocityY = 0.0f;
};
