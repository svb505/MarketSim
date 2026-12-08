#pragma once
#include <windows.h>
#include "glad/glad.h"
#include <GLFW/glfw3.h>
#include <GL/glu.h>
#include "environnement.h"
#include "camera.h"
#include "building.h"
#include "weather.h"
#include "model.h"
#include "variables.h"
#include "bot.h"
#include "marketSystem.h"
#include "svbmath.h"

extern float height;
extern int step;
extern float yaw;
extern float pitch;

extern svbmath::Vec3 secCam;

void setHeight(float h);
float getHeight();
void drawSecurityCam(int ECRANW, int ECRANH, Camera& cam, Bot& bot, Building& build, OBJModel& pers,
    OBJModel& base, MarketSystem& market, double dt, float myWalkBlend, float myWalkPhase);
