#pragma once
#include "camera.h"
#include "marketSystem.h"
#include "svbmath.h"
#include "sound.h"

inline bool isDown(GLFWwindow* w, int key);
inline bool isPressed(GLFWwindow* w, int key, bool& prev);

void processInput(GLFWwindow* window, Camera& cam, MarketSystem& drone, float dt,
	svbmath::Vec3 point,Sound& sound);