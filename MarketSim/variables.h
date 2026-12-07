#pragma once
#include <string>
#include <nlohmann//json.hpp>

using json = nlohmann::json;

struct FPS {
    double deltaTime = 0.0;
    float fpsTimer = 0.0f, fps = 0.0f, minFps = 0.0f, maxFps = 0.0f;
    int frames = 0;
};

extern bool fullscreen;
extern float MAX_RENDER_DIST;
extern std::string objName;
extern float myBalance;
extern int ECRAN_W;
extern int ECRAN_H;
extern float sensitivity;
extern bool hideCursor;
extern bool canTakeObj;
extern bool canDrawEquipModel;
extern bool placeObj;
extern bool canCreateDrone;
extern float priceForT1;
extern float priceForT2;
extern float priceForController1;
extern float priceForGoggles1;
extern float priceForController2;
extern float priceForGoggles2;
extern bool isOpen;
extern int sallesForDay;
extern std::string currLang;
extern json lang;
extern std::vector<float> ratings;
extern int level;

extern int purchasesForAllTime;
extern int purchasesForSession;
extern int losses;
extern float sessionTime;

extern float profitForSession;

extern int lvlTwoRequiredPurchases;
extern int lvlThreeRequiredPurchases;
extern bool isWinter;
extern int sessionNumber;
extern bool iInWalking;
extern bool raiseTheArms;