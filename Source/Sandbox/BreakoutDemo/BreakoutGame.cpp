#include "BreakoutGame.h"

#include <algorithm>
#include <cmath>

BreakoutGame::BreakoutGame()
{
    for (int row = 0; row < BreakoutRules::BrickRows; row++)
    {
        for (int column = 0; column < BreakoutRules::BrickColumns; column++)
        {
            const int index = row * BreakoutRules::BrickColumns + column;
            m_BrickCenterX[index] = BreakoutRules::BrickFirstCenterX + column * BreakoutRules::BrickColumnPitch;
            m_BrickCenterY[index] = BreakoutRules::BrickTopCenterY - row * BreakoutRules::BrickRowPitch;
            m_BrickAlive[index] = true;
        }
    }

    Reset();
}

void BreakoutGame::Reset()
{
    m_Ticks = 0;
    m_PreviousInputMask = 0;
    ResetBoard();
}

void BreakoutGame::Tick(float deltaTime, std::uint32_t inputMask)
{
    const float dt = std::isfinite(deltaTime) && deltaTime > 0.0f
        ? std::min(deltaTime, BreakoutRules::MaxFrameDelta)
        : 0.0f;

    const std::uint32_t pressed = inputMask & ~m_PreviousInputMask;
    m_PreviousInputMask = inputMask;
    m_Ticks++;

    // R 任意阶段重开；Won/Lost 时 Space 也重开。重开本身不消耗同帧的 Space 边沿去发球。
    if ((pressed & BreakoutInput::Restart) != 0 ||
        ((pressed & BreakoutInput::Serve) != 0 && (m_Phase == BreakoutPhase::Won || m_Phase == BreakoutPhase::Lost)))
    {
        ResetBoard();
        return;
    }

    if (m_Phase == BreakoutPhase::Playing)
    {
        MovePaddle(dt, inputMask);
        SimulateBall(dt);
        return;
    }

    MovePaddle(dt, inputMask);
    if (m_Phase == BreakoutPhase::Ready)
    {
        PlaceBallOnPaddle();
        if ((pressed & BreakoutInput::Serve) != 0)
        {
            m_Phase = BreakoutPhase::Playing;
            m_BallVelocityX = BreakoutRules::BallSpeed * std::sin(BreakoutRules::ServeAngleRadians);
            m_BallVelocityY = BreakoutRules::BallSpeed * std::cos(BreakoutRules::ServeAngleRadians);
        }
    }
}

BreakoutSnapshot BreakoutGame::Snapshot() const
{
    BreakoutSnapshot snapshot{};
    snapshot.phase = m_Phase;
    snapshot.lives = m_Lives;
    snapshot.score = m_Score;
    snapshot.bricksRemaining = m_BricksRemaining;
    snapshot.ticks = m_Ticks;
    snapshot.paddleX = m_PaddleX;
    snapshot.ballX = m_BallX;
    snapshot.ballY = m_BallY;
    snapshot.ballVelocityX = m_BallVelocityX;
    snapshot.ballVelocityY = m_BallVelocityY;

    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        snapshot.bricks[i].centerX = m_BrickCenterX[i];
        snapshot.bricks[i].centerY = m_BrickCenterY[i];
        snapshot.bricks[i].alive = m_BrickAlive[i];
        snapshot.bricks[i].row = i / BreakoutRules::BrickColumns;
    }

    return snapshot;
}

void BreakoutGame::ArrangeBallForTest(float x, float y, float velocityX, float velocityY, float paddleCenterX)
{
    m_Phase = BreakoutPhase::Playing;
    const float limit = BreakoutRules::ArenaHalfWidth - BreakoutRules::PaddleHalfWidth;
    m_PaddleX = std::clamp(paddleCenterX, -limit, limit);
    m_BallX = x;
    m_BallY = y;
    m_BallVelocityX = velocityX;
    m_BallVelocityY = velocityY;
}

void BreakoutGame::ResetBoard()
{
    m_Phase = BreakoutPhase::Ready;
    m_Lives = BreakoutRules::StartingLives;
    m_Score = 0;
    m_BricksRemaining = BreakoutRules::BrickCapacity;
    m_BrickAlive.fill(true);
    m_PaddleX = 0.0f;
    PlaceBallOnPaddle();
}

void BreakoutGame::PlaceBallOnPaddle()
{
    m_BallX = m_PaddleX;
    m_BallY = BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight + BreakoutRules::BallRadius;
    m_BallVelocityX = 0.0f;
    m_BallVelocityY = 0.0f;
}

void BreakoutGame::MovePaddle(float dt, std::uint32_t inputMask)
{
    int direction = 0;
    if ((inputMask & BreakoutInput::Left) != 0) direction -= 1;
    if ((inputMask & BreakoutInput::Right) != 0) direction += 1;
    if (direction == 0 || dt <= 0.0f) return;

    const float limit = BreakoutRules::ArenaHalfWidth - BreakoutRules::PaddleHalfWidth;
    m_PaddleX = std::clamp(m_PaddleX + direction * BreakoutRules::PaddleSpeed * dt, -limit, limit);
}

void BreakoutGame::SimulateBall(float dt)
{
    if (dt <= 0.0f) return;

    // ceil 让每个子步的位移不超过 BallSpeed / SubstepRate（约 3.5），足以避免穿过半径 10 的球/高 12 的砖。
    int substeps = static_cast<int>(std::ceil(dt * BreakoutRules::SubstepRate));
    if (substeps < 1) substeps = 1;
    const float stepDelta = dt / static_cast<float>(substeps);
    for (int step = 0; step < substeps && m_Phase == BreakoutPhase::Playing; step++)
    {
        StepBall(stepDelta);
    }
}

void BreakoutGame::StepBall(float dt)
{
    m_BallX += m_BallVelocityX * dt;
    m_BallY += m_BallVelocityY * dt;

    const float horizontalLimit = BreakoutRules::ArenaHalfWidth - BreakoutRules::BallRadius;
    if (m_BallX < -horizontalLimit)
    {
        m_BallX = -horizontalLimit;
        m_BallVelocityX = std::fabs(m_BallVelocityX);
    }
    else if (m_BallX > horizontalLimit)
    {
        m_BallX = horizontalLimit;
        m_BallVelocityX = -std::fabs(m_BallVelocityX);
    }

    const float topLimit = BreakoutRules::ArenaHalfHeight - BreakoutRules::BallRadius;
    if (m_BallY > topLimit)
    {
        m_BallY = topLimit;
        m_BallVelocityY = -std::fabs(m_BallVelocityY);
    }

    if (m_BallY - BreakoutRules::BallRadius <= -BreakoutRules::ArenaHalfHeight)
    {
        LoseBall();
        return;
    }

    if (TryBounceOffPaddle()) return;
    TryHitBrick();
}

bool BreakoutGame::TryBounceOffPaddle()
{
    if (m_BallVelocityY >= 0.0f) return false;

    const float left = m_PaddleX - BreakoutRules::PaddleHalfWidth;
    const float right = m_PaddleX + BreakoutRules::PaddleHalfWidth;
    const float top = BreakoutRules::PaddleY + BreakoutRules::PaddleHalfHeight;
    const float bottom = BreakoutRules::PaddleY - BreakoutRules::PaddleHalfHeight;

    const float closestX = std::clamp(m_BallX, left, right);
    const float closestY = std::clamp(m_BallY, bottom, top);
    const float dx = m_BallX - closestX;
    const float dy = m_BallY - closestY;
    if (dx * dx + dy * dy > BreakoutRules::BallRadius * BreakoutRules::BallRadius) return false;

    if (m_BallY >= top)
    {
        // 落在球拍上表面：位置回弹到表面上方，角度由击球点偏移决定（中心=竖直，边缘=±60°），速率保持 420。
        m_BallY = top + BreakoutRules::BallRadius;
        const float offset = std::clamp((m_BallX - m_PaddleX) / BreakoutRules::PaddleHalfWidth, -1.0f, 1.0f);
        const float angle = offset * BreakoutRules::MaxBounceAngleRadians;
        m_BallVelocityX = BreakoutRules::BallSpeed * std::sin(angle);
        m_BallVelocityY = BreakoutRules::BallSpeed * std::cos(angle);
    }
    else
    {
        // 从侧面撞到球拍（正常发球后几乎不会发生）：水平推出并反转水平速度。
        if (m_BallX < m_PaddleX)
        {
            m_BallX = left - BreakoutRules::BallRadius;
            m_BallVelocityX = -std::fabs(m_BallVelocityX);
        }
        else
        {
            m_BallX = right + BreakoutRules::BallRadius;
            m_BallVelocityX = std::fabs(m_BallVelocityX);
        }
    }

    return true;
}

void BreakoutGame::TryHitBrick()
{
    for (int i = 0; i < BreakoutRules::BrickCapacity; i++)
    {
        if (!m_BrickAlive[i]) continue;

        const float dx = m_BallX - m_BrickCenterX[i];
        const float dy = m_BallY - m_BrickCenterY[i];
        const float overlapX = BreakoutRules::BrickHalfWidth + BreakoutRules::BallRadius - std::fabs(dx);
        if (overlapX <= 0.0f) continue;
        const float overlapY = BreakoutRules::BrickHalfHeight + BreakoutRules::BallRadius - std::fabs(dy);
        if (overlapY <= 0.0f) continue;

        m_BrickAlive[i] = false;
        m_BricksRemaining--;
        m_Score += BreakoutRules::PointsPerBrick;

        // 用较小穿透轴决定反弹方向，并沿该轴推出，避免同一砖块连续命中。
        if (overlapX < overlapY)
        {
            if (dx >= 0.0f)
            {
                m_BallX += overlapX;
                m_BallVelocityX = std::fabs(m_BallVelocityX);
            }
            else
            {
                m_BallX -= overlapX;
                m_BallVelocityX = -std::fabs(m_BallVelocityX);
            }
        }
        else
        {
            if (dy >= 0.0f)
            {
                m_BallY += overlapY;
                m_BallVelocityY = std::fabs(m_BallVelocityY);
            }
            else
            {
                m_BallY -= overlapY;
                m_BallVelocityY = -std::fabs(m_BallVelocityY);
            }
        }

        if (m_BricksRemaining <= 0)
        {
            m_BricksRemaining = 0;
            m_Phase = BreakoutPhase::Won;
            m_BallVelocityX = 0.0f;
            m_BallVelocityY = 0.0f;
        }

        // 每个子步最多消一块砖；相邻砖块留给后续子步，避免一次穿两排后方向反转两次。
        return;
    }
}

void BreakoutGame::LoseBall()
{
    m_Lives--;
    m_BallVelocityX = 0.0f;
    m_BallVelocityY = 0.0f;

    if (m_Lives > 0)
    {
        m_Phase = BreakoutPhase::Ready;
        PlaceBallOnPaddle();
        return;
    }

    m_Lives = 0;
    m_Phase = BreakoutPhase::Lost;
    const float horizontalLimit = BreakoutRules::ArenaHalfWidth - BreakoutRules::BallRadius;
    m_BallX = std::clamp(m_BallX, -horizontalLimit, horizontalLimit);
    m_BallY = -BreakoutRules::ArenaHalfHeight + BreakoutRules::BallRadius;
}
