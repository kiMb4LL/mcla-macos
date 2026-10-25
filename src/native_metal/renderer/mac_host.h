#pragma once
#include <memory>
#include <cstdint>
#include <string>
namespace rex::system { class IGraphicsSystem; }
namespace rex::memory { class Memory; }
void MCLAConfigureMacDisplay(rex::memory::Memory* memory);
bool MCLAMacMetalActive();
void MCLASetMacMetalActive(bool active);
std::unique_ptr<rex::system::IGraphicsSystem> MCLACreateMacMetalGraphics();
bool MCLAGetNativeProgramKeys(const uint8_t*, uint32_t, uint64_t*, uint64_t*);

void MCLAMacNoteCompile(const char* kind, uint64_t key, double milliseconds);

uint32_t MCLAConsumeSwapFrameRate();
void MCLASetMacMetalFrameRate(uint32_t rate);

bool MCLAMacPrewarmEnabled();
bool MCLAMacNativeDisplayDefault();
struct MCLAMacResolutionChange { uint32_t width,height; int option; unsigned aspect; };
void MCLAMacPreviewResolution(int height);
void MCLAMacPreviewAspect(unsigned aspect);
unsigned MCLAMacAspectOption();
int MCLAMacResolutionChoiceHeight(int index);
bool MCLAMacConfirmResolution();
void MCLAMacCancelResolution();
int MCLAMacResolutionOption();
int MCLAMacResolutionCountdown();
int MCLAMacResolutionChoiceCount();
std::string MCLAMacResolutionLabel(int height);
bool MCLAMacNextResolution(MCLAMacResolutionChange& change);
bool MCLAMacFinishResolution(const MCLAMacResolutionChange& change,bool success);

bool MCLAMacFXAAEnabled();

unsigned MCLAMacTextureFilter();
float MCLAMacMaterialLodBias();
unsigned MCLAMacTextureValidationSamples();

unsigned MCLAMacAntialiasingMode();

const char* MCLAMacSettingsFileName();

bool MCLAMacMinMaxAlphaFixEnabled();
bool MCLAMacAerialLightingFixEnabled();
