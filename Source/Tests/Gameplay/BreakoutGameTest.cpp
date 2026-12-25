#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>

#include "../../Sandbox/BreakoutDemo/BreakoutGame.h"

namespace
{
    constexpr float Dt = 1.0f / 60.0f;

    int PhaseInt(BreakoutPhase phase)
    {
        return static_cast<int>(phase);
    }

    int AliveBrickCount(const BreakoutSnapshot &snapshot)
    {
        int count = 0;
        for (const BreakoutBrickSnapshot &brick : snapshot.bricks)
        {
            if (brick.alive) count++;
        }
        return count;
    }

    float Speed(const BreakoutSnapshot &snapshot)
    {
        return std::sqrt(snapshot.ballVelocityX * snapshot.ballVelocityX + snapshot.ballVelocityY * snapshot.ballVelocityY);
    }

    bool IsFinite(float value)
    {
        return std::isfinite(value) != 0;
    }

    /// <summary>
    /// 测试用自动球拍：Playing 时把球拍移向下落球与最近存活砖列之间的反算击球点
    /// （用“上表面到目标砖底边的竖直距离”和球拍边缘 60° 的映射求偏移）；不是游戏规则的一部分。
    /// Ready 时按一次 Space 发球，Lost 时按一次 R 重开。
    /// </summary>
    std::uint32_t BotInput(const BreakoutSnapshot &s, std::uint32_t previousMask)
    {
        std::uint32_t input = 0;
        const float limit = BreakoutRules::ArenaHalfWidth - BreakoutRules::PaddleHalfWidth;

        if (s.phase == BreakoutPhase::Playing)
        {
            int targetBrick = -1;
            float nearestX = std::numeric_limits<float>::max();
            for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
            {
                if (!s.bricks[i].alive) continue;
                const float distance = std::fabs(s.bricks[i].centerX - s.ballX);
                if (distance < nearestX)
                {
                    nearestX = distance;
                    targetBrick = i;
                }
            }

            if (targetBrick >= 0)
            {
                const float paddleSurfaceY = BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight + BreakoutRules::BallRadius;
                const float rise = s.bricks[targetBrick].centerY - BreakoutRules::BrickHalfHeight - BreakoutRules::BallRadius - paddleSurfaceY;
                const float desiredAngle = std::clamp(
                    std::atan2(s.bricks[targetBrick].centerX - s.ballX, std::max(rise, 1.0f)),
                    -BreakoutRules::MaxBounceAngleRadians, BreakoutRules::MaxBounceAngleRadians);
                const float offsetPixels = desiredAngle / BreakoutRules::MaxBounceAngleRadians * BreakoutRules::PaddleHalfWidth;
                const float targetPaddleX = std::clamp(s.ballX - offsetPixels, -limit, limit);
                const float delta = targetPaddleX - s.paddleX;
                if (delta < -4.0f) input |= BreakoutInput::Left;
                else if (delta > 4.0f) input |= BreakoutInput::Right;
            }
        }

        if (s.phase == BreakoutPhase::Ready && (previousMask & BreakoutInput::Serve) == 0)
            input |= BreakoutInput::Serve;

        if (s.phase == BreakoutPhase::Lost && (previousMask & BreakoutInput::Restart) == 0)
            input |= BreakoutInput::Restart;

        return input;
    }
}

TEST(BreakoutGameTest, InitialState_IsReadyWithFullFieldLayout)
{
    BreakoutGame game;
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(s.lives, 3);
    EXPECT_EQ(s.score, 0);
    EXPECT_EQ(s.bricksRemaining, 50);
    EXPECT_EQ(s.ticks, 0);
    EXPECT_EQ(AliveBrickCount(s), 50);
    EXPECT_TRUE(s.bricks.front().alive);
    EXPECT_TRUE(s.bricks.back().alive);

    EXPECT_FLOAT_EQ(s.paddleX, 0.0f);
    EXPECT_FLOAT_EQ(s.ballX, s.paddleX);
    EXPECT_FLOAT_EQ(s.ballY, BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight + BreakoutRules::BallRadius);
    EXPECT_FLOAT_EQ(s.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(s.ballVelocityY, 0.0f);

    // 球/拍都在场地内（球心按半径收缩到可玩区域）。
    EXPECT_GE(s.ballX - BreakoutRules::BallRadius, -BreakoutRules::ArenaHalfWidth);
    EXPECT_LE(s.ballX + BreakoutRules::BallRadius, BreakoutRules::ArenaHalfWidth);
    EXPECT_GE(s.ballY - BreakoutRules::BallRadius, -BreakoutRules::ArenaHalfHeight);
    EXPECT_LE(s.ballY + BreakoutRules::BallRadius, BreakoutRules::ArenaHalfHeight);
    EXPECT_GE(s.paddleX - BreakoutRules::PaddleHalfWidth, -BreakoutRules::ArenaHalfWidth);
    EXPECT_LE(s.paddleX + BreakoutRules::PaddleHalfWidth, BreakoutRules::ArenaHalfWidth);
    EXPECT_GE(BreakoutRules::PaddleY - BreakoutRules::PaddleHalfHeight, -BreakoutRules::ArenaHalfHeight);
    EXPECT_LE(BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight, BreakoutRules::ArenaHalfHeight);

    int perRow[BreakoutRules::BrickRows]{};
    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        const BreakoutBrickSnapshot &brick = s.bricks[i];
        EXPECT_EQ(brick.row, i / BreakoutRules::BrickColumns);
        ASSERT_GE(brick.row, 0);
        ASSERT_LT(brick.row, BreakoutRules::BrickRows);
        perRow[brick.row]++;
        EXPECT_FLOAT_EQ(brick.centerX, BreakoutRules::BrickFirstCenterX + (i % BreakoutRules::BrickColumns) * BreakoutRules::BrickColumnPitch);
        EXPECT_FLOAT_EQ(brick.centerY, BreakoutRules::BrickTopCenterY - (i / BreakoutRules::BrickColumns) * BreakoutRules::BrickRowPitch);
        EXPECT_GE(brick.centerX - BreakoutRules::BrickHalfWidth, -BreakoutRules::ArenaHalfWidth);
        EXPECT_LE(brick.centerX + BreakoutRules::BrickHalfWidth, BreakoutRules::ArenaHalfWidth);
        EXPECT_GE(brick.centerY - BreakoutRules::BrickHalfHeight, -BreakoutRules::ArenaHalfHeight);
        EXPECT_LE(brick.centerY + BreakoutRules::BrickHalfHeight, BreakoutRules::ArenaHalfHeight);
    }
    for (int row = 0; row < BreakoutRules::BrickRows; row++)
    {
        EXPECT_EQ(perRow[row], BreakoutRules::BrickColumns);
    }
}

TEST(BreakoutGameTest, RulesConstants_DescribeSensiblePlayableField)
{
    EXPECT_EQ(BreakoutRules::BrickColumns, 10);
    EXPECT_EQ(BreakoutRules::BrickRows, 5);
    EXPECT_EQ(BreakoutRules::BrickCapacity, 50);
    EXPECT_EQ(BreakoutRules::StartingLives, 3);
    EXPECT_EQ(BreakoutRules::PointsPerBrick, 100);

    EXPECT_FLOAT_EQ(BreakoutRules::ArenaHalfWidth, 640.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::ArenaHalfHeight, 360.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::PaddleHalfWidth, 80.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::PaddleHalfHeight, 12.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::PaddleY, -300.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::PaddleSpeed, 720.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BallRadius, 10.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BallSpeed, 420.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BrickHalfWidth, 48.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BrickHalfHeight, 12.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BrickColumnPitch, 104.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::BrickRowPitch, 32.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::ServeAngleRadians, 25.0f * BreakoutRules::Pi / 180.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::MaxBounceAngleRadians, 60.0f * BreakoutRules::Pi / 180.0f);
    EXPECT_FLOAT_EQ(BreakoutRules::MaxFrameDelta, 0.1f);
    EXPECT_FLOAT_EQ(BreakoutRules::SubstepRate, 120.0f);

    // 行/列之间留有 8 单位空隙，整个 10×5 砖阵在场内并与球拍保持明显间距。
    EXPECT_GT(BreakoutRules::BrickColumnPitch, 2.0f * BreakoutRules::BrickHalfWidth);
    EXPECT_GT(BreakoutRules::BrickRowPitch, 2.0f * BreakoutRules::BrickHalfHeight);
    const float gridWidth = BreakoutRules::BrickColumns * 2.0f * BreakoutRules::BrickHalfWidth +
                            (BreakoutRules::BrickColumns - 1) * (BreakoutRules::BrickColumnPitch - 2.0f * BreakoutRules::BrickHalfWidth);
    EXPECT_LT(gridWidth, 2.0f * BreakoutRules::ArenaHalfWidth);
    EXPECT_LT(BreakoutRules::BrickTopCenterY + BreakoutRules::BrickHalfHeight, BreakoutRules::ArenaHalfHeight);
    EXPECT_GT(BreakoutRules::BrickTopCenterY - (BreakoutRules::BrickRows - 1) * BreakoutRules::BrickRowPitch - BreakoutRules::BrickHalfHeight,
              BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight);

    // 满速球在每个子步的位移小于球半径和砖块半高，子步足以避免高速穿砖。
    const float maxSubstepTravel = BreakoutRules::BallSpeed / BreakoutRules::SubstepRate;
    EXPECT_LT(maxSubstepTravel, BreakoutRules::BallRadius);
    EXPECT_LT(maxSubstepTravel, 2.0f * BreakoutRules::BrickHalfHeight);
}

TEST(BreakoutGameTest, Space_ServesBallAndHoldingDoesNotRetrigger)
{
    BreakoutGame game;
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(s.ticks, 1);
    EXPECT_NEAR(Speed(s), 420.0f, 0.01f);
    EXPECT_GT(s.ballVelocityY, 0.0f);
    EXPECT_GT(s.ballVelocityX, 0.0f);
    // 发球这一帧只给速度；从下一帧开始积分位移。
    EXPECT_NEAR(s.ballY, -278.0f, 0.001f);
    EXPECT_EQ(s.bricksRemaining, 50);
    EXPECT_EQ(s.lives, 3);

    // 按住 Space 不能再次触发发球/重置；球应继续按速度前进。
    const float lastX = s.ballX;
    const float lastY = s.ballY;
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot held = game.Snapshot();
    EXPECT_EQ(PhaseInt(held.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(held.ticks, 2);
    EXPECT_EQ(held.bricksRemaining, 50);
    EXPECT_EQ(held.lives, 3);
    EXPECT_TRUE(held.ballX != lastX || held.ballY != lastY);

    // 松开后再按，Playing 中的 Space 也不应有副作用。
    game.Tick(Dt, 0);
    const BreakoutSnapshot before = game.Snapshot();
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot after = game.Snapshot();
    EXPECT_EQ(PhaseInt(after.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(after.score, before.score);
    EXPECT_EQ(after.bricksRemaining, before.bricksRemaining);
}

TEST(BreakoutGameTest, Paddle_MovesAndClampsAtArenaEdges)
{
    BreakoutGame game;
    const float leftLimit = -(BreakoutRules::ArenaHalfWidth - BreakoutRules::PaddleHalfWidth);

    for (int i = 0; i < 600; i++) game.Tick(Dt, BreakoutInput::Left);
    const BreakoutSnapshot left = game.Snapshot();
    EXPECT_FLOAT_EQ(left.paddleX, leftLimit);
    EXPECT_FLOAT_EQ(left.ballX, left.paddleX);
    EXPECT_FLOAT_EQ(left.ballY, -278.0f);
    EXPECT_EQ(PhaseInt(left.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(left.lives, 3);

    for (int i = 0; i < 2400; i++) game.Tick(Dt, BreakoutInput::Right);
    const BreakoutSnapshot right = game.Snapshot();
    EXPECT_FLOAT_EQ(right.paddleX, -leftLimit);
    EXPECT_FLOAT_EQ(right.ballX, right.paddleX);

    // 单帧只移动 PaddleSpeed * dt；左右同时按互相抵消。
    const BreakoutSnapshot before = game.Snapshot();
    game.Tick(Dt, BreakoutInput::Left);
    const BreakoutSnapshot moved = game.Snapshot();
    EXPECT_NEAR(moved.paddleX, before.paddleX - BreakoutRules::PaddleSpeed * Dt, 0.001f);
    game.Tick(Dt, BreakoutInput::Left | BreakoutInput::Right);
    const BreakoutSnapshot cancelled = game.Snapshot();
    EXPECT_FLOAT_EQ(cancelled.paddleX, moved.paddleX);

    // Ready 时球一直停在上表面；D 也能把球拍从左边移回来。
    for (int i = 0; i < 60; i++) game.Tick(Dt, BreakoutInput::Right);
    const BreakoutSnapshot back = game.Snapshot();
    EXPECT_GT(back.paddleX, cancelled.paddleX + 1.0f);
    EXPECT_FLOAT_EQ(back.ballX, back.paddleX);
    EXPECT_FLOAT_EQ(back.ballY, -278.0f);
}

TEST(BreakoutGameTest, Ball_BouncesOffSideWalls)
{
    BreakoutGame right;
    right.ArrangeBallForTest(620.0f, -200.0f, 600.0f, 0.0f);
    right.Tick(0.05f, 0);
    const BreakoutSnapshot r = right.Snapshot();

    EXPECT_NEAR(r.ballX, 615.0f, 0.001f);
    EXPECT_LT(r.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(r.ballVelocityY, 0.0f);
    EXPECT_FLOAT_EQ(r.ballY, -200.0f);
    EXPECT_EQ(r.bricksRemaining, 50);
    EXPECT_EQ(r.score, 0);
    EXPECT_NEAR(Speed(r), 600.0f, 0.01f);

    BreakoutGame left;
    left.ArrangeBallForTest(-620.0f, -200.0f, -600.0f, 0.0f);
    left.Tick(0.05f, 0);
    const BreakoutSnapshot l = left.Snapshot();
    EXPECT_NEAR(l.ballX, -615.0f, 0.001f);
    EXPECT_GT(l.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(l.ballY, -200.0f);

    EXPECT_LE(r.ballX, BreakoutRules::ArenaHalfWidth - BreakoutRules::BallRadius + 0.001f);
    EXPECT_LE(r.ballX + BreakoutRules::BallRadius, BreakoutRules::ArenaHalfWidth + 0.001f);
    EXPECT_GE(l.ballX, -(BreakoutRules::ArenaHalfWidth - BreakoutRules::BallRadius) - 0.001f);
    EXPECT_GE(l.ballX - BreakoutRules::BallRadius, -BreakoutRules::ArenaHalfWidth - 0.001f);
}

TEST(BreakoutGameTest, Ball_BouncesOffTopWall)
{
    BreakoutGame game;
    game.ArrangeBallForTest(0.0f, 330.0f, 0.0f, 300.0f, 0.0f);
    game.Tick(0.1f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_LT(s.ballVelocityY, 0.0f);
    EXPECT_FLOAT_EQ(s.ballVelocityX, 0.0f);
    EXPECT_LE(s.ballY, 350.0f + 0.001f);
    // 子步数向上取整使实际回弹点可能略早于 350；只要求已回弹且仍在 330 之上、350 之下。
    EXPECT_GT(s.ballY, 330.0f);
    EXPECT_LE(s.ballY, 350.0f);
    EXPECT_NEAR(Speed(s), 300.0f, 0.01f);
    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(s.bricksRemaining, 50);
}

TEST(BreakoutGameTest, Paddle_CenterHit_BouncesStraightUp)
{
    BreakoutGame game;
    // 球心贴着球拍上表面再向下 1 单位（上表面 y=-288，半径 10）：应判定碰撞并弹到表面上方。
    game.ArrangeBallForTest(0.0f, -277.0f, 0.0f, -300.0f, 0.0f);
    game.Tick(0.005f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_GT(s.ballVelocityY, 0.0f);
    EXPECT_NEAR(s.ballVelocityY, 420.0f, 0.01f);
    EXPECT_NEAR(s.ballVelocityX, 0.0f, 0.01f);
    EXPECT_NEAR(s.ballY, -278.0f, 0.001f);
    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(s.lives, 3);
    EXPECT_EQ(s.bricksRemaining, 50);
}

TEST(BreakoutGameTest, Paddle_OffsetHit_SetsAngleAndKeepsSpeed)
{
    // 偏移 +40：offset=0.5，角度 30°。
    BreakoutGame right;
    right.ArrangeBallForTest(40.0f, -277.0f, 0.0f, -300.0f, 0.0f);
    right.Tick(0.005f, 0);
    const BreakoutSnapshot r = right.Snapshot();
    EXPECT_NEAR(r.ballVelocityX, 420.0f * std::sin(BreakoutRules::Pi / 6.0f), 0.02f);
    EXPECT_NEAR(r.ballVelocityY, 420.0f * std::cos(BreakoutRules::Pi / 6.0f), 0.02f);
    EXPECT_GT(r.ballVelocityY, 0.0f);
    EXPECT_GT(r.ballVelocityX, 0.0f);
    EXPECT_NEAR(Speed(r), 420.0f, 0.01f);

    // 偏移 -40 镜像。
    BreakoutGame left;
    left.ArrangeBallForTest(-40.0f, -277.0f, 0.0f, -300.0f, 0.0f);
    left.Tick(0.005f, 0);
    const BreakoutSnapshot l = left.Snapshot();
    EXPECT_NEAR(l.ballVelocityX, -420.0f * std::sin(BreakoutRules::Pi / 6.0f), 0.02f);
    EXPECT_NEAR(l.ballVelocityY, 420.0f * std::cos(BreakoutRules::Pi / 6.0f), 0.02f);
    EXPECT_LT(l.ballVelocityX, 0.0f);
    EXPECT_GT(l.ballVelocityY, 0.0f);

    // x=80 正好在球拍右边缘：offset=1，角度封顶 60°。
    BreakoutGame edge;
    edge.ArrangeBallForTest(80.0f, -277.0f, 0.0f, -300.0f, 0.0f);
    edge.Tick(0.005f, 0);
    const BreakoutSnapshot e = edge.Snapshot();
    EXPECT_NEAR(e.ballVelocityX, 420.0f * std::sin(BreakoutRules::Pi / 3.0f), 0.02f);
    EXPECT_NEAR(e.ballVelocityY, 420.0f * std::cos(BreakoutRules::Pi / 3.0f), 0.02f);
    EXPECT_NEAR(Speed(e), 420.0f, 0.01f);

    // 中心左右的速度方向必须相反，且速率相同。
    EXPECT_GT(r.ballVelocityX, 0.0f);
    EXPECT_LT(l.ballVelocityX, 0.0f);
    EXPECT_NEAR(std::fabs(r.ballVelocityY), std::fabs(l.ballVelocityY), 0.001f);
}

TEST(BreakoutGameTest, Paddle_SideHit_PushesOutAndReversesHorizontalVelocity)
{
    BreakoutGame game;
    // 球心在球拍右边缘外 8、低于上表面（中心 y=-298.5 < top -288），从右侧撞到球拍侧面。
    game.ArrangeBallForTest(88.0f, -298.0f, -100.0f, -100.0f, 0.0f);
    game.Tick(0.005f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_GT(s.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(s.ballVelocityX, 100.0f);
    EXPECT_FLOAT_EQ(s.ballVelocityY, -100.0f);
    EXPECT_NEAR(s.ballX, BreakoutRules::PaddleHalfWidth + BreakoutRules::BallRadius, 0.001f);
    EXPECT_EQ(s.lives, 3);
    EXPECT_EQ(s.bricksRemaining, 50);
    EXPECT_EQ(s.score, 0);
}

TEST(BreakoutGameTest, Brick_BottomHit_RemovesBrickScoresAndBounces)
{
    BreakoutGame game;
    constexpr int brick = 45; // 底行第 6 列：中心 (52, 96)
    const BreakoutSnapshot initial = game.Snapshot();
    EXPECT_FLOAT_EQ(initial.bricks[brick].centerX, 52.0f);
    EXPECT_FLOAT_EQ(initial.bricks[brick].centerY, 96.0f);
    EXPECT_TRUE(initial.bricks[brick].alive);

    // 球从砖块正下方往上撞：起始 y=75，一子步（0.005s）走 1.5 到 76.5，进入砖底。
    game.ArrangeBallForTest(52.0f, 75.0f, 0.0f, 300.0f, 0.0f);
    game.Tick(0.005f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_FALSE(s.bricks[brick].alive);
    EXPECT_EQ(s.bricksRemaining, 49);
    EXPECT_EQ(s.score, 100);
    EXPECT_EQ(AliveBrickCount(s), 49);
    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_LT(s.ballVelocityY, 0.0f);
    EXPECT_NEAR(s.ballVelocityX, 0.0f, 0.0001f);
    EXPECT_NEAR(Speed(s), 300.0f, 0.01f);
    EXPECT_NEAR(s.ballY, 96.0f - 12.0f - 10.0f, 0.001f);
    EXPECT_LE(s.ballY + BreakoutRules::BallRadius, 96.0f - 12.0f + 0.001f);

    // 下一帧向下离开，不应再次命中或重复加分。
    game.Tick(0.005f, 0);
    const BreakoutSnapshot next = game.Snapshot();
    EXPECT_EQ(next.score, 100);
    EXPECT_EQ(next.bricksRemaining, 49);
    EXPECT_LT(next.ballY, s.ballY);
    EXPECT_EQ(next.lives, 3);
}

TEST(BreakoutGameTest, Brick_SideHit_BouncesHorizontally)
{
    BreakoutGame game;
    constexpr int brick = 40; // 底行最左列：中心 (-468, 96)，左边缘 -516
    const BreakoutSnapshot initial = game.Snapshot();
    EXPECT_FLOAT_EQ(initial.bricks[brick].centerX, -468.0f);

    // 球心在砖左边缘左侧 9（半径 10，重叠 1），速度向右 300。
    game.ArrangeBallForTest(-525.0f, 96.0f, 300.0f, 0.0f, 0.0f);
    game.Tick(0.005f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_FALSE(s.bricks[brick].alive);
    EXPECT_EQ(s.bricksRemaining, 49);
    EXPECT_EQ(s.score, 100);
    EXPECT_LT(s.ballVelocityX, 0.0f);
    EXPECT_NEAR(s.ballVelocityY, 0.0f, 0.0001f);
    EXPECT_NEAR(s.ballY, 96.0f, 0.001f);
    EXPECT_NEAR(s.ballX, -468.0f - 48.0f - 10.0f, 0.001f);
    EXPECT_NEAR(Speed(s), 300.0f, 0.01f);
}

TEST(BreakoutGameTest, ClearingAllBricks_TransitionsToWon_AndSpaceRestarts)
{
    BreakoutGame game;

    // 按索引升序逐块从正下方撞击；每块砖只会被安排命中一次。
    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        const BreakoutSnapshot before = game.Snapshot();
        EXPECT_TRUE(before.bricks[i].alive);
        game.ArrangeBallForTest(
            before.bricks[i].centerX,
            before.bricks[i].centerY - BreakoutRules::BrickHalfHeight - BreakoutRules::BallRadius + 1.0f,
            0.0f, 300.0f, 0.0f);
        game.Tick(0.005f, 0);
        const BreakoutSnapshot after = game.Snapshot();

        EXPECT_FALSE(after.bricks[i].alive);
        EXPECT_EQ(after.bricksRemaining, 49 - i);
        EXPECT_EQ(after.score, 100 * (i + 1));
        EXPECT_EQ(AliveBrickCount(after), 49 - i);

        if (i < BreakoutRules::BrickCapacity - 1)
        {
            EXPECT_EQ(PhaseInt(after.phase), PhaseInt(BreakoutPhase::Playing));
        }
        else
        {
            EXPECT_EQ(PhaseInt(after.phase), PhaseInt(BreakoutPhase::Won));
            EXPECT_EQ(after.bricksRemaining, 0);
            EXPECT_EQ(after.score, 5000);
            EXPECT_FLOAT_EQ(after.ballVelocityX, 0.0f);
            EXPECT_FLOAT_EQ(after.ballVelocityY, 0.0f);
        }
    }

    const BreakoutSnapshot won = game.Snapshot();
    EXPECT_EQ(AliveBrickCount(won), 0);
    EXPECT_EQ(won.lives, 3);

    // Won 后无输入帧保持 Won，且不再加分。
    game.Tick(Dt, 0);
    const BreakoutSnapshot stillWon = game.Snapshot();
    EXPECT_EQ(PhaseInt(stillWon.phase), PhaseInt(BreakoutPhase::Won));
    EXPECT_EQ(stillWon.score, 5000);

    // Won 时 Space 重开为 Ready（上一帧输入为 0，可以直接按）。
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot reset = game.Snapshot();
    EXPECT_EQ(PhaseInt(reset.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(reset.score, 0);
    EXPECT_EQ(reset.lives, 3);
    EXPECT_EQ(reset.bricksRemaining, 50);
    EXPECT_EQ(AliveBrickCount(reset), 50);
    EXPECT_FLOAT_EQ(reset.paddleX, 0.0f);
    EXPECT_FLOAT_EQ(reset.ballX, 0.0f);
    EXPECT_FLOAT_EQ(reset.ballY, -278.0f);
    EXPECT_FLOAT_EQ(reset.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(reset.ballVelocityY, 0.0f);

    // 重开那一帧按住的 Space 不应被当成发球；必须先松开，再重新按。
    game.Tick(Dt, BreakoutInput::Serve);
    EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Ready));
    game.Tick(Dt, 0);
    game.Tick(Dt, BreakoutInput::Serve);
    EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Playing));
}

TEST(BreakoutGameTest, BallLoss_LivesLost_ThenLost_AndRestart)
{
    BreakoutGame game;
    game.Tick(Dt, BreakoutInput::Serve);
    EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Playing));

    // 先打掉一块砖，验证掉命/重开前的比分与砖块状态。
    game.ArrangeBallForTest(52.0f, 75.0f, 0.0f, 300.0f, 0.0f);
    game.Tick(0.005f, 0);
    const BreakoutSnapshot scored = game.Snapshot();
    EXPECT_EQ(scored.score, 100);
    EXPECT_EQ(scored.bricksRemaining, 49);

    // 在球拍够不到的右侧把球向下送到底部：lives 3 → 2，回 Ready 且保留分数/砖块。
    game.ArrangeBallForTest(200.0f, -340.0f, 0.0f, -300.0f, 0.0f);
    game.Tick(0.05f, 0);
    const BreakoutSnapshot lostOne = game.Snapshot();
    EXPECT_EQ(lostOne.lives, 2);
    EXPECT_EQ(PhaseInt(lostOne.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(lostOne.score, 100);
    EXPECT_EQ(lostOne.bricksRemaining, 49);
    EXPECT_FLOAT_EQ(lostOne.ballX, lostOne.paddleX);
    EXPECT_NEAR(lostOne.ballY, -278.0f, 0.001f);
    EXPECT_FLOAT_EQ(lostOne.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(lostOne.ballVelocityY, 0.0f);

    // 再丢两条命：2 → 1（Ready）→ 0（Lost）。
    for (int remaining = 1; remaining >= 0; remaining--)
    {
        game.Tick(Dt, BreakoutInput::Serve); // Ready → Playing（上一帧输入为 0，Serve 是新的边沿）
        EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Playing));
        game.Tick(Dt, 0); // 释放 Serve，并让球再走一帧
        game.ArrangeBallForTest(200.0f, -340.0f, 0.0f, -300.0f, 0.0f);
        game.Tick(0.05f, 0);
        const BreakoutSnapshot after = game.Snapshot();
        EXPECT_EQ(after.lives, remaining);
        EXPECT_EQ(after.score, 100);
        EXPECT_EQ(after.bricksRemaining, 49);
        if (remaining > 0)
        {
            EXPECT_EQ(PhaseInt(after.phase), PhaseInt(BreakoutPhase::Ready));
            EXPECT_NEAR(after.ballY, -278.0f, 0.001f);
        }
        else
        {
            EXPECT_EQ(PhaseInt(after.phase), PhaseInt(BreakoutPhase::Lost));
            EXPECT_FLOAT_EQ(after.ballVelocityX, 0.0f);
            EXPECT_FLOAT_EQ(after.ballVelocityY, 0.0f);
            EXPECT_GE(after.ballY, -BreakoutRules::ArenaHalfHeight);
            EXPECT_LE(after.ballY, BreakoutRules::ArenaHalfHeight);
        }
    }

    const BreakoutSnapshot lost = game.Snapshot();
    EXPECT_EQ(PhaseInt(lost.phase), PhaseInt(BreakoutPhase::Lost));
    EXPECT_EQ(lost.lives, 0);
    EXPECT_EQ(lost.bricksRemaining, 49);
    EXPECT_EQ(lost.score, 100);

    // Lost 时 Space 重开（上一帧输入为 0）。
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot resetBySpace = game.Snapshot();
    EXPECT_EQ(PhaseInt(resetBySpace.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(resetBySpace.lives, 3);
    EXPECT_EQ(resetBySpace.score, 0);
    EXPECT_EQ(resetBySpace.bricksRemaining, 50);
    EXPECT_EQ(AliveBrickCount(resetBySpace), 50);
    EXPECT_FLOAT_EQ(resetBySpace.paddleX, 0.0f);
    EXPECT_FLOAT_EQ(resetBySpace.ballX, 0.0f);

    // 重开后按住 Space 不自动发球；移动球拍后再按 R，应从 Playing 重置为 Ready 且球拍回中心。
    game.Tick(Dt, BreakoutInput::Serve);
    EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Ready));
    game.Tick(Dt, 0);
    game.Tick(Dt, BreakoutInput::Serve | BreakoutInput::Right);
    const BreakoutSnapshot playing = game.Snapshot();
    EXPECT_EQ(PhaseInt(playing.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_GT(playing.paddleX, 0.0f);
    for (int i = 0; i < 120; i++) game.Tick(Dt, 0);
    const BreakoutSnapshot midGame = game.Snapshot();
    EXPECT_GT(midGame.ticks, playing.ticks);

    game.Tick(Dt, BreakoutInput::Restart);
    const BreakoutSnapshot afterR = game.Snapshot();
    EXPECT_EQ(PhaseInt(afterR.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(afterR.lives, 3);
    EXPECT_EQ(afterR.score, 0);
    EXPECT_EQ(afterR.bricksRemaining, 50);
    EXPECT_EQ(AliveBrickCount(afterR), 50);
    EXPECT_FLOAT_EQ(afterR.paddleX, 0.0f);
    EXPECT_FLOAT_EQ(afterR.ballX, 0.0f);
    EXPECT_FLOAT_EQ(afterR.ballVelocityX, 0.0f);
    EXPECT_FLOAT_EQ(afterR.ballVelocityY, 0.0f);

    // 按住 R 不重复重置：下一帧 R 仍“按住”、Left 是新按下的键，球拍应只移动一帧的距离。
    game.Tick(Dt, BreakoutInput::Restart | BreakoutInput::Left);
    EXPECT_NEAR(game.Snapshot().paddleX, -BreakoutRules::PaddleSpeed * Dt, 0.001f);
    game.Tick(Dt, BreakoutInput::Restart | BreakoutInput::Left);
    EXPECT_NEAR(game.Snapshot().paddleX, -2.0f * BreakoutRules::PaddleSpeed * Dt, 0.001f);
}

TEST(BreakoutGameTest, LargeDeltaTime_UsesSubstepsToHitBrick)
{
    // dt=0.1 时单子步上限 1/120s。球速 840 时每子步约 6.46 单位，从 y=40 出发必经过砖 45 的底边。
    // 若没有子步，一帧位移 84 会从 y=40 跳到 124，直接越过砖带 [74,118] 而不触发命中。
    BreakoutGame game;
    game.ArrangeBallForTest(52.0f, 40.0f, 0.0f, 840.0f, 0.0f);
    game.Tick(0.1f, 0);
    const BreakoutSnapshot s = game.Snapshot();

    EXPECT_FALSE(s.bricks[45].alive);
    EXPECT_EQ(s.bricksRemaining, 49);
    EXPECT_EQ(s.score, 100);
    EXPECT_LT(s.ballVelocityY, 0.0f);
    EXPECT_NEAR(Speed(s), 840.0f, 0.02f);
    EXPECT_LE(s.ballY, 74.001f);
    EXPECT_GE(s.ballY, -360.0f);
    EXPECT_LE(s.ballY, 360.0f);
    EXPECT_GE(s.ballX, -640.0f);
    EXPECT_LE(s.ballX, 640.0f);
    EXPECT_EQ(PhaseInt(s.phase), PhaseInt(BreakoutPhase::Playing));
    EXPECT_EQ(s.lives, 3);
    EXPECT_EQ(AliveBrickCount(s), 49);

    // 同样的路径用 12 帧小步长（共 0.1s）应得到等价的终态。
    BreakoutGame small;
    small.ArrangeBallForTest(52.0f, 40.0f, 0.0f, 840.0f, 0.0f);
    for (int i = 0; i < 12; i++) small.Tick(0.1f / 12.0f, 0);
    const BreakoutSnapshot t = small.Snapshot();
    EXPECT_EQ(t.bricksRemaining, s.bricksRemaining);
    EXPECT_EQ(t.score, s.score);
    EXPECT_NEAR(t.ballX, s.ballX, 0.01f);
    EXPECT_NEAR(t.ballY, s.ballY, 0.01f);
    EXPECT_NEAR(t.ballVelocityX, s.ballVelocityX, 0.01f);
    EXPECT_NEAR(t.ballVelocityY, s.ballVelocityY, 0.02f);
}

TEST(BreakoutGameTest, DeltaTime_IsClampedAndStateStaysBounded)
{
    // 无砖/无球拍区域：y=-200，水平向右 420，x=0。dt=5 被钳到 0.1 → 只应前进 42。
    BreakoutGame game;
    game.ArrangeBallForTest(0.0f, -200.0f, 420.0f, 0.0f, 0.0f);
    game.Tick(5.0f, 0);
    const BreakoutSnapshot s = game.Snapshot();
    EXPECT_NEAR(s.ballX, 42.0f, 0.01f);
    EXPECT_FLOAT_EQ(s.ballY, -200.0f);
    EXPECT_FLOAT_EQ(s.ballVelocityX, 420.0f);
    EXPECT_EQ(s.ticks, 1);

    // NaN / 负数 / 0 dt 允许处理输入边沿但不移动球。
    game.Tick(std::numeric_limits<float>::quiet_NaN(), 0);
    const BreakoutSnapshot nan = game.Snapshot();
    EXPECT_FLOAT_EQ(nan.ballX, s.ballX);
    EXPECT_FLOAT_EQ(nan.ballY, s.ballY);
    EXPECT_EQ(nan.ticks, 2);
    game.Tick(-1.0f, 0);
    EXPECT_FLOAT_EQ(game.Snapshot().ballX, s.ballX);
    game.Tick(0.0f, 0);
    EXPECT_FLOAT_EQ(game.Snapshot().ballX, s.ballX);

    // 连续大 dt（0.25s，均被钳到 0.1s）：球心永不越出可玩区域，阶段/命/分数都在合法范围。
    BreakoutGame sweep;
    sweep.Tick(Dt, BreakoutInput::Serve);
    bool sawPlaying = false;
    for (int i = 0; i < 400; i++)
    {
        sweep.Tick(0.25f, 0);
        const BreakoutSnapshot b = sweep.Snapshot();
        sawPlaying = sawPlaying || b.phase == BreakoutPhase::Playing;
        EXPECT_TRUE(IsFinite(b.ballX));
        EXPECT_TRUE(IsFinite(b.ballY));
        EXPECT_GE(b.ballX, -630.001f) << "frame " << i;
        EXPECT_LE(b.ballX, 630.001f) << "frame " << i;
        EXPECT_GE(b.ballY, -350.001f) << "frame " << i;
        EXPECT_LE(b.ballY, 350.001f) << "frame " << i;
        EXPECT_GE(b.lives, 0);
        EXPECT_LE(b.lives, 3);
        EXPECT_GE(b.score, 0);
        EXPECT_LE(b.score, 5000);
        EXPECT_GE(b.bricksRemaining, 0);
        EXPECT_LE(b.bricksRemaining, 50);
        EXPECT_GE(PhaseInt(b.phase), PhaseInt(BreakoutPhase::Ready));
        EXPECT_LE(PhaseInt(b.phase), PhaseInt(BreakoutPhase::Lost));
        if (b.phase != BreakoutPhase::Playing) break;
    }
    EXPECT_TRUE(sawPlaying);
}

TEST(BreakoutGameTest, Determinism_IdenticalInputProducesIdenticalStates)
{
    BreakoutGame a;
    BreakoutGame b;
    std::uint32_t previousMask = 0;

    for (int tick = 0; tick < 1800; tick++)
    {
        // 自动球拍 + 发球/重开，输入只由上一帧快照和上一个 held mask 决定；
        // 如果任一实例不同步，后续轨迹会立刻分叉并被状态比较发现。
        const BreakoutSnapshot snapshot = a.Snapshot();
        const std::uint32_t input = BotInput(snapshot, previousMask);
        previousMask = input;

        // dt 每帧略有变化，覆盖 60fps 附近的抖动；两实例使用同一序列。
        const float dt = Dt + ((tick % 7) - 3) * 0.0007f;
        a.Tick(dt, input);
        b.Tick(dt, input);

        ASSERT_TRUE(a.Snapshot() == b.Snapshot()) << "diverged at tick " << tick;
    }

    const BreakoutSnapshot end = a.Snapshot();
    EXPECT_EQ(end.ticks, 1800);
    EXPECT_TRUE(end.score > 0 || end.bricksRemaining < 50 || end.lives < 3);
}

TEST(BreakoutGameTest, FullPlaythrough_AutopilotClearsAllBricksAndRestarts)
{
    BreakoutGame game;
    std::uint32_t previousMask = 0;
    int ticks = 0;
    int restartsFromLost = 0;
    bool won = false;

    for (; ticks < 300000; ticks++)
    {
        const BreakoutSnapshot s = game.Snapshot();
        if (s.phase == BreakoutPhase::Won)
        {
            won = true;
            break;
        }

        const std::uint32_t input = BotInput(s, previousMask);
        if (s.phase == BreakoutPhase::Lost && (input & BreakoutInput::Restart) != 0) restartsFromLost++;
        game.Tick(Dt, input);
        previousMask = input;
    }

    ASSERT_TRUE(won) << "autopilot did not clear 50 bricks within 300000 ticks; last phase="
                     << PhaseInt(game.Snapshot().phase) << " ticks=" << ticks
                     << " restartsFromLost=" << restartsFromLost;
    const BreakoutSnapshot final = game.Snapshot();
    std::cout << "[ INFO ] Breakout autopilot cleared 50 bricks in " << ticks
              << " ticks (" << static_cast<double>(ticks) / 60.0 << "s simulated), Lives left "
              << final.lives << ", R-restarts from Lost " << restartsFromLost << "\n";
    EXPECT_EQ(PhaseInt(final.phase), PhaseInt(BreakoutPhase::Won));
    EXPECT_EQ(final.bricksRemaining, 0);
    EXPECT_EQ(final.score, 5000);
    EXPECT_EQ(AliveBrickCount(final), 0);
    EXPECT_GE(final.lives, 1);
    EXPECT_LE(final.lives, 3);
    EXPECT_GT(ticks, 60);

    // 从 Won 用 Space 回到 Ready，再走完整开局链路。
    game.Tick(Dt, 0);
    game.Tick(Dt, BreakoutInput::Serve);
    const BreakoutSnapshot reset = game.Snapshot();
    EXPECT_EQ(PhaseInt(reset.phase), PhaseInt(BreakoutPhase::Ready));
    EXPECT_EQ(reset.score, 0);
    EXPECT_EQ(reset.bricksRemaining, 50);
    EXPECT_EQ(reset.lives, 3);
    EXPECT_EQ(AliveBrickCount(reset), 50);

    game.Tick(Dt, 0);
    game.Tick(Dt, BreakoutInput::Serve);
    EXPECT_EQ(PhaseInt(game.Snapshot().phase), PhaseInt(BreakoutPhase::Playing));
}
