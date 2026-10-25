#pragma once
#include <memory>
#include <rex/system/interfaces/graphics.h>
// Keep the pinned SDK vtable intact: title commands belong to this adapter.
class MCLANativeGraphicsSystem : public rex::system::IGraphicsSystem {
public:
  virtual uint32_t GetTitleCommandAbi(uint32_t title) const = 0;
  virtual bool SubmitTitleCommand(uint32_t title, uint32_t abi, const void* command, size_t size) = 0;
};
std::unique_ptr<MCLANativeGraphicsSystem> MCLACreateHandwrittenMetalRenderer();
