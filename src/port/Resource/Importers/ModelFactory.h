#pragma once

#include <ship/resource/Resource.h>
#include <ship/resource/ResourceFactoryBinary.h>

#include <cstdint>
#include <memory>

#include "core2/model.h"

namespace Factories {
int ModelTextureIndex(uintptr_t image, bool* palette = nullptr);
BKGfxList* VanillaDisplayList(std::unique_ptr<u64[]>& list, BKModelBin* modelBin, bool pixels);

class ResourceFactoryBinaryModelV0 : public Ship::ResourceFactoryBinary {
public:
    std::shared_ptr<Ship::IResource> ReadResource(std::shared_ptr<Ship::File> file,
                                                  std::shared_ptr<Ship::ResourceInitData> initData) override;
};
}; // namespace Factories
