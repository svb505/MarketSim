#pragma once
#include "svbmath.h"
#include "camera.h"
#include "marketSystem.h"
#include "building.h"
#include "sound.h"
#include "model.h"
#include <vector>
#include <memory>

enum class BotState {
    GoingToShelf,
    GoingToCash,
    Leaving,
    CaughtStealing
};

struct PurchasedItem {
    float basePrice;
    float sellPrice;
};

class Bot {
private:
    svbmath::Vec3 position;
    svbmath::Vec3 shelfApproachTarget;
    svbmath::Vec3 targetShelf;
    svbmath::Vec3 cashTarget;

    std::string droneModel;

    BotState state = BotState::GoingToShelf;

    std::vector<std::unique_ptr<OBJModel>> models;
    
    const int humansCount = 5; 

    int humanId = 0;

    float yaw = 0.0f;
    float speed = 3.5f;

    float walkPhase = 0.0f;   
    float walkBlend = 0.0f; 

    bool carryingDrone = false;

    bool sirenPlaying = false;
    bool active = false;

    float globalPrice = 0.0f;

    bool findDrone(MarketSystem& market);
    bool takeDrone(MarketSystem& market);

    void moveTo(const svbmath::Vec3& target,
        float dt,
        Building& building);

public:
    void init(GLFWwindow* win);

    bool checkCollision(const svbmath::Vec3& newPos, Building& building);
    void update(float dt, Camera& cam,MarketSystem& market, Building& building, Sound& sound, bool moving);

    void draw();

    bool isActive() const;

    float calculateRating(const std::vector<PurchasedItem>& items);
    void spawn(MarketSystem& market, Building& building);
};