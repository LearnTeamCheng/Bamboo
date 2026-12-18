#include "../Core/Time.h"

#include "../Bamboo/Graphics/Renderer.h"
#include "../Bamboo/Graphics/Renderer2D.h"
#include "../Bamboo/Core/Log.h"
#include "Application.h"

namespace Bamboo
{
    Application *Application::s_Instance = nullptr;

    Application::Application(const std::string &name) : Application(name,60) 
    {
    }

    Application::Application(const std::string &name, int fps) :m_Running(true), m_Minimize(false)
    {
        s_Instance = this;

        SetFPS(fps);
        Log::Init();

        m_Window = Window::Create({name});

        m_Window->SetEventCallback(BIND_CALLBACK_FN(Application::OnEvent));

        m_SceneManager = CreateScope<SceneManager>();
        m_AssetManager = CreateScope<AssetManager>();

        // 顺序要紧：AssetManager 必须先创建（它持有白纹理），再把它作为
        // ITextureSource 注入渲染器 —— 渲染层因此能解析纹理但不必依赖 AssetManager。
        Renderer2D::Init(m_AssetManager.get());
        Renderer::Init();

        // 把资源管理器注入当前场景。系统通过 SystemContext 拿到它来解析资源句柄
        // （组件存的是可序列化的 AssetHandle，绘制前要解析成纹理 id）。
        if (auto scene = m_SceneManager->GetActiveScene())
        {
            scene->SetAssetManager(m_AssetManager.get());
        }
    }

    Application::~Application()
    {
        Renderer::Shutdown();
    }

    void Application::Run()
    {
        Time::Initialize();

        while (IsRunning())
        {
            Time::Update();
            float deltaTime = Time::GetDeltaTime();

            m_SceneManager->GetActiveScene()->Update(deltaTime);
            m_Window.get()->Update();
        }
    }

    void Application::Stop()
    {
        m_Running = false;
    }

    bool Application::IsRunning()
    {
        return m_Running;
    }

    void Application::OnEvent(Event &event)
    {
        EventDispatcher dispatcher(event);

        dispatcher.Dispatch<ApplicationClosedEvent>(BIND_CALLBACK_FN(Application::OnWindowClose));
        dispatcher.Dispatch<ApplicationResizeEvent>(BIND_CALLBACK_FN(Application::OnWindowResize));
    }

    bool Application::OnWindowClose(ApplicationClosedEvent &event)
    {
        m_Running = false;
        return true;
    }

    bool Application::OnWindowResize(ApplicationResizeEvent &event)
    {
        if (event.GetHeight() == 0 || event.GetWidth() == 0)
        {
            // 最小化了
            m_Minimize = true;
            return false;
        }
        m_Minimize = false;
        Renderer::OnWindowResize(event.GetWidth(), event.GetHeight());

        return false;
    }

    void Application::SetFPS(int fps)
    {
        m_FPS = fps;
        m_FrameTime = 1.0f / m_FPS;
    }

}