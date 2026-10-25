// Exercise the same SDL3 gamepad mappings as the macOS game launcher.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>

int main(int argc, char** argv) {
  SDL_SetMainReady();
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  if (!SDL_Init(SDL_INIT_GAMEPAD)) {
    std::fprintf(stderr, "SDL gamepad initialization failed: %s\n", SDL_GetError());
    return 1;
  }
  const char* database = argc > 1 ? argv[1] : "config/gamecontrollerdb.txt";
  const int loaded = SDL_AddGamepadMappingsFromFile(database);
  std::printf("SDL %d; mappings loaded: %d (%s)\n", SDL_GetVersion(), loaded, database);
  if (loaded < 0) {
    std::fprintf(stderr, "Mapping load failed: %s\n", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  const unsigned seconds = argc > 2 ? static_cast<unsigned>(std::atoi(argv[2])) : 20;
  if (!seconds || seconds > 60) {
    std::fprintf(stderr, "Test duration must be 1..60 seconds\n");
    SDL_Quit();
    return 1;
  }
  std::map<SDL_JoystickID, SDL_Gamepad*> pads;
  std::map<SDL_JoystickID, std::array<int, SDL_GAMEPAD_AXIS_COUNT>> axes;
  unsigned connections = 0, buttons = 0, movements = 0;
  auto open = [&](SDL_JoystickID id) {
    if (pads.contains(id)) return;
    SDL_Gamepad* pad = SDL_OpenGamepad(id);
    if (!pad) {
      std::fprintf(stderr, "Open gamepad %u failed: %s\n", id, SDL_GetError());
      return;
    }
    pads[id] = pad;
    ++connections;
    char guid[33] = {};
    SDL_GUIDToString(SDL_GetJoystickGUID(SDL_GetGamepadJoystick(pad)), guid, sizeof(guid));
    char* mapping = SDL_GetGamepadMapping(pad);
    std::printf("CONNECTED id=%u name=%s GUID=%s vendor=%04x product=%04x connection=%d\n",
                id, SDL_GetGamepadName(pad), guid, SDL_GetGamepadVendor(pad),
                SDL_GetGamepadProduct(pad), int(SDL_GetJoystickConnectionState(SDL_GetGamepadJoystick(pad))));
    std::printf("MAPPING %s\n", mapping ? mapping : "(none)");
    SDL_free(mapping);
  };
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  for (int i = 0; i < count; ++i) open(ids[i]);
  SDL_free(ids);
  std::printf("Move both sticks, press A/B/X/Y and both triggers. Testing for %u seconds.\n", seconds);
  std::fflush(stdout);
  const Uint64 end = SDL_GetTicks() + Uint64(seconds) * 1000;
  while (SDL_GetTicks() < end) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_GAMEPAD_ADDED) open(event.gdevice.which);
      else if (event.type == SDL_EVENT_GAMEPAD_REMOVED) {
        auto it = pads.find(event.gdevice.which);
        if (it != pads.end()) { SDL_CloseGamepad(it->second); pads.erase(it); }
        std::printf("DISCONNECTED id=%u\n", event.gdevice.which);
      } else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        ++buttons;
        std::printf("BUTTON id=%u %s\n", event.gbutton.which,
                    SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(event.gbutton.button)));
      } else if (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && event.gaxis.axis < SDL_GAMEPAD_AXIS_COUNT) {
        int& previous = axes[event.gaxis.which][event.gaxis.axis];
        if (std::abs(int(event.gaxis.value) - previous) >= 4000) {
          previous = event.gaxis.value;
          ++movements;
          std::printf("AXIS id=%u %s=%d\n", event.gaxis.which,
                      SDL_GetGamepadStringForAxis(static_cast<SDL_GamepadAxis>(event.gaxis.axis)), previous);
        }
      }
    }
    std::fflush(stdout);
    SDL_Delay(10);
  }
  for (auto [id, pad] : pads) SDL_CloseGamepad(pad);
  SDL_Quit();
  std::printf("RESULT connections=%u button_presses=%u axis_changes=%u\n", connections, buttons, movements);
  return connections ? 0 : 2;
}
