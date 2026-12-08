#include <windows.h>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "input.h"
#include <cmath>
#include "camera.h"
#include "variables.h"
#include "marketSystem.h"
#include "svbmath.h"
#include "sound.h"
#include "actions.h"

void toggleFullscreen(GLFWwindow* window) {
    fullscreen = !fullscreen;

    if (fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);

        glfwSetWindowMonitor(window, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }
    else {
        glfwSetWindowMonitor(window, nullptr, 100, 100, 1280, 720, GLFW_DONT_CARE);
    }
}
inline bool isDown(GLFWwindow* w, int key) {
    return glfwGetKey(w, key) == GLFW_PRESS;
}
inline bool isPressed(GLFWwindow* w, int key, bool& prev) {
    bool curr = glfwGetKey(w, key) == GLFW_PRESS;
    bool result = curr && !prev;
    prev = curr;
    return result;
}

void processInput(GLFWwindow* window, Camera& cam, MarketSystem& drone,float dt,
    svbmath::Vec3 point, Sound& sound) {
    cam.getOldCamPos() = cam.getCamPos();

    auto& params = cam.getCamParams();
    auto& pos = cam.getCamPos();

    const float moveSpeed = 10.0f;
    float currentSpeed = moveSpeed;
    const float rotateSpeed = 60.0f;

    float yawRad = params.cameraYaw * 3.1415926f / 180.0f;

    float forwardX = sin(yawRad);
    float forwardZ = cos(yawRad);

    float rightX = cos(yawRad);
    float rightZ = -sin(yawRad);

    static bool prevAlt = false;
    static bool prevE = false;
    static bool prevF11 = false;

    bool pressE = isPressed(window, GLFW_KEY_E, prevE);

    iInWalking = false;
    
    if (pressE) {
        if (canDrawEquipModel && placeObj) {
            drone.addPlacedObj(objName, point);

            canDrawEquipModel = false;
            objName.clear();
            placeObj = false;
            raiseTheArms = false;
        }
        else if (!canDrawEquipModel && canTakeObj) {
            auto& boxes = drone.getOrderEquip();

            for (auto& box : boxes) {
                if (!box.render) continue;

                if (!canInteract(cam.getCamPos(),cam.getCamForward(), box.pos, 4.0f))
                    continue;

                if (box.currentIndex >= 0 &&
                    box.currentIndex < static_cast<int>(box.equip.size())) {

                    objName = box.equip[box.currentIndex];
                    ++box.currentIndex;

                    raiseTheArms = true;
                    canDrawEquipModel = true;
                    break;
                }
            }
        }
        else if (canCreateDrone) {
            drone.consumeComponents();      
            canCreateDrone = false;
            objName = getStringFromJson("DRONE_Assemblee");
            canDrawEquipModel = true;
            raiseTheArms = true;
        }
    }
    if (isPressed(window, GLFW_KEY_LEFT_ALT, prevAlt)) hideCursor = !hideCursor;
    if (isDown(window, GLFW_KEY_LEFT_SHIFT)) currentSpeed *= 2;
    if (isDown(window, GLFW_KEY_ESCAPE)) glfwSetWindowShouldClose(window, true);
    if (isDown(window, GLFW_KEY_W)) {
        iInWalking = true;

        auto& src = sound.sources["Steps"];

        ALint state;

        alGetSourcei(src, AL_SOURCE_STATE, &state);
    
        if (!sound.stepsPlayed) {
            sound.playSound(src, cam.getCamPos());

            sound.stepsPlayed = true;
        }

        if (state == AL_STOPPED) sound.stepsPlayed = false;


        pos.x += forwardX * currentSpeed * dt;
        pos.z += forwardZ * currentSpeed * dt;
    }
    if (isDown(window, GLFW_KEY_S)) {
        iInWalking = true;

        auto& src = sound.sources["Steps"];

        ALint state;

        alGetSourcei(src, AL_SOURCE_STATE, &state);

        if (!sound.stepsPlayed) {
            sound.playSound(src, cam.getCamPos());

            sound.stepsPlayed = true;
        }

        if (state == AL_STOPPED) sound.stepsPlayed = false;

        pos.x -= forwardX * currentSpeed * dt;
        pos.z -= forwardZ * currentSpeed * dt;
    }
    if (isDown(window, GLFW_KEY_A)) {
        iInWalking = true;

        auto& src = sound.sources["Steps"];

        ALint state;

        alGetSourcei(src, AL_SOURCE_STATE, &state);

        if (!sound.stepsPlayed) {
            sound.playSound(src, cam.getCamPos());

            sound.stepsPlayed = true;
        }

        if (state == AL_STOPPED) sound.stepsPlayed = false;

        pos.x += rightX * currentSpeed * dt;
        pos.z += rightZ * currentSpeed * dt;
    }
    if (isDown(window, GLFW_KEY_D)) {
        iInWalking = true;

        auto& src = sound.sources["Steps"];

        ALint state;

        alGetSourcei(src, AL_SOURCE_STATE, &state);

        if (!sound.stepsPlayed) {
            sound.playSound(src, cam.getCamPos());

            sound.stepsPlayed = true;
        }

        if (state == AL_STOPPED) sound.stepsPlayed = false;

        pos.x -= rightX * currentSpeed * dt;
        pos.z -= rightZ * currentSpeed * dt;
    }
    if (isPressed(window, GLFW_KEY_F11, prevF11)) toggleFullscreen(window);
    if (isDown(window, GLFW_KEY_G)) {
        auto p = cam.getCamPos();
        std::cout << p.x << " " << p.y << " " << p.z << "\n";
    };
}