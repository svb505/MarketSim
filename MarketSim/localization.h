#pragma once
#include <string>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

extern json baseLang;

void recoveryLang();
void getLangJson();
std::string returnStringFromLang(std::string key);