// Screen factories. Flow: Boot -> Titles -> Sources -> Workspace
//                                  Titles -(Y)-> Saves & transfers -> Workspace
#pragma once
#include <memory>

#include "app/app.hpp"
#include "platform/sources.hpp"

namespace app {

std::unique_ptr<Screen> makeBootScreen();
std::unique_ptr<Screen> makeTitlesScreen(std::vector<platform::TitleInfo> titles, std::string warning);
std::unique_ptr<Screen> makeSourcesScreen(platform::TitleInfo title);
std::unique_ptr<Screen> makeExtrasScreen();
// Loads, backs up and opens a source; shows guidance instead when it cannot.
// Must be called from deferred work. `message` receives the guidance.
void openSource(App& a, platform::SaveSource source, std::string& message);

}  // namespace app
