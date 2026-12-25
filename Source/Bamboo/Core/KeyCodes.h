#pragma once

#include <cstdint>
namespace Bamboo
{
   using KeyCode = uint16_t;
   namespace Key
   {

      enum : KeyCode
      {
         // GLFW 键码（见 glfw3.h）；Input::IsKeyPressed 直接把它们传给 glfwGetKey。
         // 注意 GLFW_KEY_RIGHT=262、GLFW_KEY_LEFT=263，方向键的数值不是左右镜像的。
         Space = 32,
         Left = 263,
         Right = 262,

         A = 65,
         B = 66,
         C = 67,
         D = 68,
         E = 69,
         F = 70,
         G = 71,
         H = 72,
         I = 73,
         J = 74,
         K = 75,
         L = 76,
         M = 77,
         N = 78,
         O = 79,
         P = 80,
         Q = 81,
         R = 82,
         S = 83,
         T = 84,
         U = 85,
         V = 86,
         W = 87,
         X = 88,
         Y = 89,
         Z = 90,

      };
   };

}