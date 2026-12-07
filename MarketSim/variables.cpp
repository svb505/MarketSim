#include <string>
#include <nlohmann//json.hpp>

using json = nlohmann::json;

float MAX_RENDER_DIST        = 40.0f;
std::string objName          = "";
int ECRAN_W                  = 1400;
int ECRAN_H                  = 900;
float sensitivity            = 0.05f;
float myBalance              = 3000.0f;
bool fullscreen              = false;
bool hideCursor              = true;
bool canTakeObj              = false;
bool canDrawEquipModel       = false;
bool placeObj                = false;
bool canCreateDrone          = false;
bool iInWalking              = false;
bool raiseTheArms            = false;
float priceForT1             = 0.0f;
float priceForT2             = 0.0f;
float priceForController1    = 0.0f;
float priceForGoggles1       = 0.0f;
float priceForController2    = 0.0f;
float priceForGoggles2       = 0.0f;
int sallesForDay             = 0;
bool isOpen                  = false;
std::string currLang         = "FR";
json lang;
std::vector<float> ratings;
int level                     = 0;
int purchasesForAllTime       = 0;
int purchasesForSession       = 0;
int lvlTwoRequiredPurchases   = 3;
int lvlThreeRequiredPurchases = 6;
bool isWinter                 = false;
int losses                    = 0;
float sessionTime             = 0.0f;
int sessionNumber             = 0;
float profitForSession        = 0.0f;