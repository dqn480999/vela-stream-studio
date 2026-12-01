#pragma once

#include "core/Config.hpp"
#include "render/Renderer.hpp"

#include <cstdint>
#include <memory>

namespace vela {

class ISource {
public:
    virtual ~ISource() = default;

    virtual void configure(const SourceData& source) = 0;
    virtual void tick() = 0;
    virtual GLuint texture() const = 0;
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual bool isColor() const { return false; }
    virtual uint32_t color() const { return 0; }
};

std::unique_ptr<ISource> createSource(SourceType type);

}
