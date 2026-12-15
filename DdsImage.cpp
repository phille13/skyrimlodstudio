#include "DdsImage.h"
#include "DdsHeader.h"
#include "../core/BinaryReader.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <stdexcept>

namespace {
struct Color { std::uint8_t r,g,b,a; };

std::uint8_t expand5(unsigned v) { return static_cast<std::uint8_t>((v << 3) | (v >> 2)); }
std::uint8_t expand6(unsigned v) { return static_cast<std::uint8_t>((v << 2) | (v >> 4)); }

Color rgb565(std::uint16_t c) {
    return {expand5((c >> 11) & 31), expand6((c >> 5) & 63), expand5(c & 31), 255};
}

std::array<Color,4> colorPalette(const std::uint8_t* b, bool forceFour) {
    const auto c0 = static_cast<std::uint16_t>(b[0] | (b[1] << 8));
    const auto c1 = static_cast<std::uint16_t>(b[2] | (b[3] << 8));
    std::array<Color,4> p{};
    p[0]=rgb565(c0); p[1]=rgb565(c1);
    if (c0 > c1 || forceFour) {
        p[2] = {static_cast<std::uint8_t>((2*p[0].r+p[1].r)/3),
                static_cast<std::uint8_t>((2*p[0].g+p[1].g)/3),
                static_cast<std::uint8_t>((2*p[0].b+p[1].b)/3),255};
        p[3] = {static_cast<std::uint8_t>((p[0].r+2*p[1].r)/3),
                static_cast<std::uint8_t>((p[0].g+2*p[1].g)/3),
                static_cast<std::uint8_t>((p[0].b+2*p[1].b)/3),255};
    } else {
        p[2] = {static_cast<std::uint8_t>((p[0].r+p[1].r)/2),
                static_cast<std::uint8_t>((p[0].g+p[1].g)/2),
                static_cast<std::uint8_t>((p[0].b+p[1].b)/2),255};
        p[3] = {0,0,0,0};
    }
    return p;
}

void put(RgbaImage& image, unsigned x, unsigned y, const Color& c) {
    if (x >= image.width || y >= image.height) return;
    const auto i=(static_cast<std::size_t>(y)*image.width+x)*4;
    image.pixels[i]=c.r; image.pixels[i+1]=c.g;
    image.pixels[i+2]=c.b; image.pixels[i+3]=c.a;
}

void decodeBc1Block(const std::uint8_t* b, RgbaImage& out, unsigned bx, unsigned by) {
    const auto palette=colorPalette(b,false);
    const std::uint32_t indices = static_cast<std::uint32_t>(b[4]) |
        (static_cast<std::uint32_t>(b[5])<<8) |
        (static_cast<std::uint32_t>(b[6])<<16) |
        (static_cast<std::uint32_t>(b[7])<<24);
    for(unsigned y=0;y<4;++y) for(unsigned x=0;x<4;++x) {
        const unsigned n=(indices>>(2*(4*y+x)))&3;
        put(out,bx*4+x,by*4+y,palette[n]);
    }
}

std::array<std::uint8_t,8> alphaPalette(const std::uint8_t* b) {
    std::array<std::uint8_t,8> a{};
    a[0]=b[0]; a[1]=b[1];
    if(b[0]>b[1]) {
        for(int i=1;i<=6;++i)
            a[i+1]=static_cast<std::uint8_t>(((7-i)*b[0]+i*b[1])/7);
    } else {
        for(int i=1;i<=4;++i)
            a[i+1]=static_cast<std::uint8_t>(((5-i)*b[0]+i*b[1])/5);
        a[6]=0; a[7]=255;
    }
    return a;
}

void decodeBc3Block(const std::uint8_t* b, RgbaImage& out, unsigned bx, unsigned by) {
    const auto alphas=alphaPalette(b);
    std::uint64_t alphaBits=0;
    for(unsigned i=0;i<6;++i) alphaBits |= static_cast<std::uint64_t>(b[2+i])<<(8*i);
    const auto colors=colorPalette(b+8,true);
    const std::uint32_t colorBits=static_cast<std::uint32_t>(b[12]) |
        (static_cast<std::uint32_t>(b[13])<<8) |
        (static_cast<std::uint32_t>(b[14])<<16) |
        (static_cast<std::uint32_t>(b[15])<<24);
    for(unsigned y=0;y<4;++y) for(unsigned x=0;x<4;++x) {
        const unsigned n=4*y+x;
        Color c=colors[(colorBits>>(2*n))&3];
        c.a=alphas[(alphaBits>>(3*n))&7];
        put(out,bx*4+x,by*4+y,c);
    }
}
}

RgbaImage DdsImageDecoder::decodeFirstMip(const std::string& path) {
    const auto header=DdsHeaderReader::read(path);
    BinaryReader reader{std::filesystem::path(path)};
    reader.seek(128);

    std::string format=header.fourCC;
    if(format=="DX10") {
        const auto dxgiFormat=reader.readLE<std::uint32_t>();
        reader.readLE<std::uint32_t>(); // resource dimension
        reader.readLE<std::uint32_t>(); // misc flag
        reader.readLE<std::uint32_t>(); // array size
        reader.readLE<std::uint32_t>(); // miscFlags2
        if(dxgiFormat>=70 && dxgiFormat<=72) format="DXT1";
        else if(dxgiFormat>=76 && dxgiFormat<=78) format="DXT5";
        else throw std::runtime_error("DDS DX10 format not yet supported (DXGI " + std::to_string(dxgiFormat) + ")");
    }

    const bool bc1=(format=="DXT1");
    const bool bc3=(format=="DXT5");
    if(!bc1 && !bc3)
        throw std::runtime_error("DDS format not yet supported: " + format);

    RgbaImage image;
    image.width=header.width; image.height=header.height;
    const auto pixelCount=static_cast<std::uint64_t>(image.width)*image.height;
    if(pixelCount>268'435'456ULL) throw std::runtime_error("DDS image too large");
    image.pixels.assign(static_cast<std::size_t>(pixelCount)*4,0);

    const unsigned blocksX=(image.width+3)/4;
    const unsigned blocksY=(image.height+3)/4;
    const unsigned blockBytes=bc1?8:16;
    const auto needed=static_cast<std::uint64_t>(blocksX)*blocksY*blockBytes;
    if(reader.position()+needed>reader.size())
        throw std::runtime_error("DDS pixel payload is truncated");

    for(unsigned y=0;y<blocksY;++y) for(unsigned x=0;x<blocksX;++x) {
        const auto block=reader.readBytes(blockBytes);
        if(bc1) decodeBc1Block(block.data(),image,x,y);
        else decodeBc3Block(block.data(),image,x,y);
    }
    return image;
}
