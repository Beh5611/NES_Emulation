#ifndef PPUBUS_H
#define PPUBUS_H
#include <cstdint>
#include <cstddef>
#include "memory.h"

class Cartridge;

class PPUBus: public IMemory{
    private:
        Cartridge* cartridge;
        uint8_t* vram;  // Points to PPU's vram
        uint8_t* palette_ram;  // Points to PPU's palette (0x3F00-0x3FFF)
    
    public:
        PPUBus(Cartridge* cart, uint8_t* vram_ptr, uint8_t* palette_ptr);
        uint8_t read(uint16_t addr) override;
        void write(uint16_t addr, uint8_t data) override;
};

#endif