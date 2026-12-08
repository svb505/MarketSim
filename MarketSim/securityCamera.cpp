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
#include <iostream>

float height = 3.8f;
int step = 3;
float yaw = 135.0f;
float pitch = -20.0f;

svbmath::Vec3 secCam = { 1.0f, 0.6f, -1.0f };

void setHeight(float h) { height = h; }
float getHeight() { return height; }
void drawSecurityCam(int ECRANW, int ECRANH, Camera& cam, Bot& bot, Building& build, OBJModel& pers,
    OBJModel& base, MarketSystem& market, double dt, float myWalkBlend, float myWalkPhase) {

    CameraParams& params = cam.getCamParams();

    glDisable(GL_LIGHTING);

    float size = height * 0.8f;
    int miniW = ECRANW / 4;
    int miniH = ECRANH / 4;
    float aspect = (float)miniW / (float)miniH;

    glViewport(ECRANW - miniW, 30, miniW, miniH);

    svbmath::Vec3 c = build.getBuildSettings().storeCenter;

    // ---- настройки камеры ----
    float camHeight = 2.5f;     // ВЫСОТА КАМЕРЫ, меняй это число
    float horizDist = 12.0f;    // расстояние от центра магазина по горизонтали
    float targetY = 0.8f;     // на какую высоту смотрим
    float ceilingY = 3.0f;     // выше этого уровня всё срезается
    float cutDist = 3.0f;     // насколько срезаются ближние стены

    float yawRad = yaw * 3.1415926f / 180.0f;
    float hx = cos(yawRad), hz = sin(yawRad);

    // ---- проекция (один раз) ----
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(-size * aspect, size * aspect, -size, size, 0.1f, horizDist * 2.0f);

    // ---- вид (один раз) ----
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAt(c.x - hx * horizDist, camHeight, c.z - hz * horizDist,
        c.x, targetY, c.z,
        0, 1, 0);

    glClear(GL_DEPTH_BUFFER_BIT);

    // ---- плоскости отсечения (после gluLookAt) ----
    GLdouble roof[4] = { 0, -1, 0, ceilingY };
    glClipPlane(GL_CLIP_PLANE0, roof);
    glEnable(GL_CLIP_PLANE0);

    GLdouble wall[4] = { hx, 0, hz, -(hx * c.x + hz * c.z) + cutDist };
    glClipPlane(GL_CLIP_PLANE1, wall);
    glEnable(GL_CLIP_PLANE1);

    // ---- отрисовка сцены ----
    bot.draw();

    auto pos = cam.getCamPos();
    pers.DrawWalking({ pos.x, 0.0f, pos.z }, params.cameraYaw, 0.0f, myWalkPhase,
        iInWalking ? myWalkBlend : 0.0f, 35.0f, canDrawEquipModel);

    if (canDrawEquipModel && !objName.empty()) market.drawEquipModel(objName, cam, false, base);

    market.drawAllPlacedObjects(base);
    market.drawAvaibleShelfPos();
    build.DrawBuilding();

    glDisable(GL_CLIP_PLANE0);
    glDisable(GL_CLIP_PLANE1);

    // ---- рамка ----
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, miniW, 0, miniH, -1, 1);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glColor3f(1.0f, 1.0f, 1.0f);
    glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(0, 0);
    glVertex2f(miniW, 0);
    glVertex2f(miniW, miniH);
    glVertex2f(0, miniH);
    glEnd();
    glEnable(GL_DEPTH_TEST);

    // ---- возврат основной камеры ----
    glViewport(0, 0, ECRANW, ECRANH);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(params.fov, (float)ECRANW / ECRANH, params.nearPlane, params.farPlane);
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_LIGHTING);
}