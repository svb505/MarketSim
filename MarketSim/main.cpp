#ifndef GL_MULTISAMPLE
#define GL_MULTISAMPLE 0x809D
#endif
#define NOMINMAX
#include <windows.h>
#include "glad/glad.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include "securityCamera.h"
#include <iostream>
#include <cmath>
#include "camera.h"
#include "text.h"
#include "texture.h"
#include "lighting.h"
#include "environnement.h"
#include "building.h"
#include "bounds.h"
#include "variables.h"
#include "input.h"
#include "model.h"
#include <algorithm>
#include "decorations.h"
#include "text.h"
#include <format>
#include "GUI.h"
#include "marketSystem.h"
#include "actions.h"
#include "database.h"
#include "sound.h"
#include "bot.h"
#include "renders.h"
#include "logger.h"
#include "stb_image.h"
#include "localization.h"
#include "days.h"
#include "LoadingWin.h"
#include <nlohmann//json.hpp>
#include <fstream>
#include "DecorationRenderer.h"
#include "RoadRenderer.h"
#include "jsonParcer.h"
#include "statistick.h"
#include "weather.h"
#include <cmath>

using json = nlohmann::json;

json mapJson;

Camera cam;
Building build;
OBJModel base;
OBJModel personage;
Decorations decor;
Sound sound;
Bot bot;
DecorationRenderer decorationRenderer;
RoadRenderer roadRenderer;
Weather weat;


void UpdateDecorationLighting( DecorationRenderer& renderer,float hour){
    if (hour >= 7.0f && hour < 18.0f) {
        renderer.SetLightDirection({-0.4f, -1.0f, -0.3f});

        renderer.SetLightColor({1.0f, 0.96f, 0.88f});

        renderer.SetAmbientColor({ 0.3f, 0.3f, 0.3f });
    }
    else {
        renderer.SetLightDirection({0.2f, -1.0f, 0.1f});

        renderer.SetLightColor({0.12f, 0.16f, 0.28f});

        renderer.SetAmbientColor({0.035f, 0.045f, 0.08f});
    }
}
void loadMap(const std::string& path){
    std::ifstream file(path);

    if (!file.is_open()) return;

    file >> mapJson;
    file.close();
}
void updateCursorMode(GLFWwindow* window){
    if (hideCursor)  glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    else glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
}
void setMatrix(float left, float right, float bottom, float top, float nearP, float farP) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();

    glFrustum(left, right, bottom, top, nearP, farP);

    glMatrixMode(GL_MODELVIEW);
}
void countFps(FPS& fpsVars, double& lastTime, double& currentTime) {
    fpsVars.deltaTime = currentTime - lastTime;
    lastTime = currentTime;

    fpsVars.fpsTimer += fpsVars.deltaTime;
    fpsVars.frames++;

    if (fpsVars.fpsTimer >= 1.0f) {
        if (fpsVars.fps < fpsVars.minFps || fpsVars.minFps == 0.0f) fpsVars.minFps = fpsVars.fps;
        if (fpsVars.fps > fpsVars.maxFps) fpsVars.maxFps = fpsVars.fps;

        fpsVars.fps = fpsVars.frames / fpsVars.fpsTimer;
        fpsVars.frames = 0;
        fpsVars.fpsTimer = 0.0f;
    }
}
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (!hideCursor) return;

    CameraParams& params = cam.getCamParams();

    static bool first = true;
    static double lastX = 0.0;
    static double lastY = 0.0;

    if (first) {
        lastX = xpos;
        lastY = ypos;
        first = false;
        return;
    }

    double xoffset = xpos - lastX;
    double yoffset = ypos - lastY;

    lastX = xpos;
    lastY = ypos;

    xoffset *= sensitivity;
    yoffset *= sensitivity;

    params.cameraYaw += -(float)xoffset;
    params.cameraPitch -= (float)yoffset;
}
int main() {
    srand(time(NULL));

    currLang = getStringFromJson("CURR_LANG", "config.json");

    getLangJson();

    Logger::initLogger();

    GUI gui;
    MarketSystem market;

    CameraParams& params = cam.getCamParams();

    MAX_RENDER_DIST = getFloatFromJson("MAX_RENDER_DIST");
    sensitivity = getFloatFromJson("MOUSE_SENS");

    if (!dbIsExists()) createDb();

    for (auto& p : getDataForPlayer().players) {
        myBalance = p.balance;
        day = p.day;
        level = p.level;
        purchasesForAllTime = p.purchases;
    }

    int width, height, channels;
    unsigned char* pixels = stbi_load("icon.jpg", &width, &height, &channels, 4);


    if (!glfwInit()) {
        LOG_ERROR("Failed to initialize GLFW");
        return -1;
    }

    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(monitor);

    ECRAN_W = mode->width;
    ECRAN_H = mode->height;

    glfwWindowHint(GLFW_SAMPLES, 16);
    GLFWwindow* window = glfwCreateWindow(ECRAN_W, ECRAN_H, "FPV Market - V3.2.3", monitor, NULL);

    if (!window) {
        LOG_ERROR("Failed to create window");
        glfwTerminate();
        return -1;
    }

    if (pixels) {
        GLFWimage icon{ width, height, pixels };
        glfwSetWindowIcon(window, 1, &icon);
        stbi_image_free(pixels);
    }


    glfwSetWindowUserPointer(window, &cam);
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        LOG_ERROR("Failed to initialize GLAD");

        glfwDestroyWindow(window);
        glfwTerminate();

        return -1;
    }

    decorationRenderer.initWindow(window);
    roadRenderer.Initialize("shaders");

    sessionNumber = getSessionNumber();

    if (!decorationRenderer.Initialize("shaders", 1024)) {
        LOG_ERROR("Failed to initialize DecorationRenderer");
    }

    glClearColor(0.6f, 0.8f, 1.0f, 1.0f);;
    BuildFont();

    glEnable(GL_MULTISAMPLE);
    glEnable(GL_DEPTH_TEST);

    setMatrix(params.left, params.right, params.bottom, params.top, params.nearPlane,
        params.farPlane);

    double lastTime = glfwGetTime();
    FPS fpsVars;

    isWinter = getBoolFromJson("WINTER");

    initLighting();
    LoadAllTextures();
    loadMap("maps/map.json");

    roadRenderer.drawRoadsFromJson(mapJson, allTextures["ROAD"]);

    sound.setupBuffers();
    sound.createSources();

    weat.generate(cam);

    LoadingScreen::Show(window, "Loading fpv drone...");
    base.LoadOBJ("res/models/fpv/base.obj", 1.0f);
    base.LoadTexture("res/models/fpv/texture_diffuse.png");
    base.CreateVBO();

    build.CreateBuilding(window);

    LoadingScreen::Show(window, "Loading buildings...");
    decor.initDecoration("res/models/builds/rue_2_cotes_complete.obj", DecType::STREET, "");
    
    LoadingScreen::Show(window, "Loading fences...");
    decor.initDecoration("res/models/fence/city_fence.obj", DecType::FENCE, "");

    LoadingScreen::Show(window, "Loading trees...");
    decor.initDecoration("res/models/trees/tree.obj", DecType::TREE,
        "res/models/trees/tex.jpg");

    LoadingScreen::Show(window, "Loading street lamps...");
    decor.initDecoration("res/models/streetlamp/streetlamp.obj", DecType::LAMP,
        "res/models/streetlamp/texture.png");

    LoadingScreen::Show(window, "Loading benchs...");
    decor.initDecoration("res/models/bench/bench.obj", DecType::BENCH,
        "res/models/bench/bench_texture.png");

    LoadingScreen::Show(window, "Loading flowers bed...");
    decor.initDecoration("res/models/flower_bed/flower_bed.obj", DecType::FLOWER_BED,
        "res/models/flower_bed/flower_bed_texture.png");

    LoadingScreen::Show(window, "Loading trash bins...");
    decor.initDecoration("res/models/trash_bin/trash_bin.obj", DecType::TRASH_BIN,
        "res/models/trash_bin/trash_bin_texture.png");

    LoadingScreen::Show(window, "Loading traffic light...");
    decor.initDecoration("res/models/traffic_light/traffic_light.obj", DecType::TRAFFIC_LIGHT,
        "res/models/traffic_light/traffic_light_tex.png");

    LoadingScreen::Show(window, "Loading snowman...");
    decor.initDecoration("res/models/snowman/snowman.obj", DecType::SNOWMAN,
        "res/models/snowman/snowman_texture.jpg");

    LoadingScreen::Show(window, "Loading snowdrift...");
    decor.initDecoration("res/models/snowdrift/snowdrift.obj", DecType::SNOW_DRIFT,
        "res/models/snowdrift/snowdrift_texture.jpg");

    if (getBoolFromJson("WINTER")) decor.initPositions("maps/winter_map.json",decorationRenderer);
    else decor.initPositions("maps/map.json", decorationRenderer);

    glfwSetCursorPosCallback(window, mouse_callback);

    gui.setupGui(window);

    svbmath::Vec3 point;

    market.init(window);
    market.initCoordinatesForShelves(build);

    bot.init(window);

    personage.LoadOBJ("res/models/human/man.obj",1.0f);
    personage.LoadTexture("res/models/human/man_texture2.png");
    personage.CreateVBO();

    for (auto& p : getDataForPlayer().players) ratings.push_back(p.rating);

    float myWalkBlend = 0.0f;
    float myWalkPhase = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        updateCursorMode(window);

        double currentTime = glfwGetTime();

        countFps(fpsVars, lastTime, currentTime);

        sessionTime += fpsVars.deltaTime;

        if (!bot.isActive()) bot.spawn(market, build);

        bot.update(fpsVars.deltaTime, cam, market, build, sound, true);

        processInput(window, cam, market, fpsVars.deltaTime, point, sound);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        cam.setupCamera();
        
        drawSky();
        drawGround();

        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-2.0f, -2.0f);

        market.delivery(fpsVars.deltaTime);
        market.drawAllBoxes();
        market.checkIfCanPlaceInShelf(cam);

        bot.draw();

        float target = iInWalking ? 1.0f : 0.0f;

        myWalkBlend += (target - myWalkBlend) * std::min(1.0f, (float)fpsVars.deltaTime * 10.0f);

        if (target) myWalkPhase += fpsVars.deltaTime * 8.0f;

        auto pos = cam.getCamPos();
        auto params = cam.getCamParams();

        personage.DrawWalking({ pos.x, 0.0f, pos.z }, params.cameraYaw, 0.0f,myWalkPhase,
            iInWalking ? myWalkBlend : 0.0f,   35.0f, canDrawEquipModel);

        if (isWinter) {
            weat.update(cam, build.getBuildSettings(),fpsVars.deltaTime);
            weat.draw();
        }

        if (canDrawEquipModel && !objName.empty()) market.drawEquipModel(objName, cam, false, base);

        market.drawAllPlacedObjects(base);
        market.drawAvaibleShelfPos();

        bool isNight = (hour >= 20 || hour < 6);

        decorationRenderer.SetNightMode(isNight);

        decorationRenderer.UpdateStreetLights(decor);
        roadRenderer.SetLights( decorationRenderer.GetPointLights(),{ 0.25f, 0.25f, 0.28f });

        decorationRenderer.UpdateTrafficLights(fpsVars.deltaTime);
        UpdateDecorationLighting(decorationRenderer, hour);
        decorationRenderer.Render(decor, cam.getCamPos(), ECRAN_W, ECRAN_H);

        roadRenderer.RenderRoads(allTextures["ROAD"]);

        gui.renderAll(fpsVars,market, build.getBuildSettings(), build, sound);

        ImGui::Render();

        build.DrawBuilding();
        if (build.checkCollision(cam)) cam.getCamPos() = cam.getOldCamPos();

        if (build.isInsideBuilding(cam.getCamPos())) setLighting(indoorLight);
        else {
            if (hour > 4 && hour < 20) setLighting(outdoorDayLight);
            else setLighting(outdoorNightLight);
        }

        placeObj = false;

        if (canDrawEquipModel && !objName.empty()) {
            svbmath::Vec3 lookPoint;

            if (getCashRegisterLookPoint(cam.getCamPos(), cam.getCamForward(), build.getCashRegister(), lookPoint)) {
                float size = 64.0f;
                float x = ECRAN_W / 2.0f;
                float y = ECRAN_H / 2.0f;

                render2DIcon("HAND", { x, y }, size);

                RenderTextHUD(x - 30.0f, y - 30.0f, 1.0f, 1.0f, 1.0f, "E", ECRAN_W, ECRAN_H);

                point = lookPoint;
                placeObj = true;
            }
        }


        market.checkBoxesIntersection(cam);
        market.checkIfCanCreateDrone(cam, build.getCashRegister());

        if (decor.checkCollision(cam)) cam.getCamPos() = cam.getOldCamPos();

        if (market.getShowText()) {
            RenderTextHUD(ECRAN_W / 2, ECRAN_H / 2, 1.0f, 0.0f, 0.0f,
                "Your package has arrived", ECRAN_W, ECRAN_H);
        }

        if (build.isSecuritySystem()) {
            drawSecurityCam(ECRAN_W, ECRAN_H, cam, bot, build, personage, base, market, fpsVars.deltaTime,
                myWalkBlend, myWalkPhase);
        }

        countDays(fpsVars.deltaTime);

        drawPointInCenter();

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
        glfwPollEvents();
    }
    Stat stat = { profitForSession, sallesForDay, losses, sessionTime };

    saveStatistickToJSON(stat);

    changePlayerConfig("WINTER", isWinter, "config.json");
    changePlayerConfig("MAX_RENDER_DIST", MAX_RENDER_DIST, "config.json");
    changePlayerConfig("MOUSE_SENS", sensitivity, "config.json");

    saveDayToDb(day);
    saveLevelAndPurchasesToDb(level,purchasesForSession);

    decorationRenderer.Shutdown();
    Logger::shutDown();

    gui.destroyGui();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

