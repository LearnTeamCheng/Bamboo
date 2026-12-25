#include "OpenGLContext.h"
#include "./Core/Log.h"
#include "../Bamboo/Core/Assert.h"
#include<glad/glad.h>
#include<GLFW/glfw3.h>

namespace Bamboo {

    OpenGLContext::OpenGLContext(GLFWwindow* windowHandle)
        : m_WindowHandle(windowHandle)
    {
    
    }

   void OpenGLContext::Initialize(){

        glfwMakeContextCurrent(m_WindowHandle);
        int status = gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);
        BAMBOO_ASSERT(status, "glad init failed");

        const char *glVersion = reinterpret_cast<const char *>(glGetString(GL_VERSION));
        int major = 0;
        int minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        BAMBOO_ASSERT((major > 4) || (major == 4 && minor >= 5),
                      "OpenGL 4.5 core is required, got {}.{} ({})",
                      major, minor, glVersion ? glVersion : "<unknown>");
        BAMBOO_ASSERT(glCreateBuffers != nullptr &&
                          glCreateTextures != nullptr &&
                          glTextureStorage2D != nullptr &&
                          glTextureSubImage2D != nullptr &&
                          glTextureParameteri != nullptr &&
                          glBindTextureUnit != nullptr &&
                          glNamedBufferData != nullptr &&
                          glNamedBufferSubData != nullptr,
                      "OpenGL 4.5 direct state access entry points are unavailable");
        BAMBOO_CORE_INFO("OpenGL context: {} ({}.{})", glVersion ? glVersion : "<unknown>",
                         major, minor);
   
    }


    void OpenGLContext::SwapBuffers(){
        glfwSwapBuffers(m_WindowHandle);
    }
}
