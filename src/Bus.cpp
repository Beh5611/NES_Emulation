#include "Bus.h"
#include "cartridge.h"
// improve the bus:read with bitwise & (x % n == x & (n-1))
// example 
// 0x0FFF & 0x07FF

// 0000 1111 1111 1111 
// 0000 0111 1111 1111   & 
// =====================
// 0000 0111 1111 1111

// 0010 0000 0000 0111
// 0000 0000 0000 0111    &
// ===================
// 0000 0000 0000 0111
uint8_t Bus::read(uint16_t addr)
{
    if(addr <= 0x1FFF){
        return ram.read(addr & 0x07FF);
    }
    else if(0x2000 <= addr && addr <= 0x3FFF){
        
        return ppu.read(addr);
    }
    else if(0x8000 <= addr && addr <= 0xFFFF ){
        return cartridge->cpu_read(addr);
    }

    return 0;

}

void Bus::write(uint16_t addr, uint8_t data)
{   
    if(addr <= 0x1FFF){
        ram.write(addr & 0x07FF, data);
    }
    else if(0x2000 <= addr && addr <= 0x3FFF){
        // PPU registers (mirrored every 8 bytes)
        ppu.write(addr, data);
    }
    else if(0x4000 <= addr && addr <= 0x4017){
        // APU and I/O registers
        // TODO: Implement APU
    }
    else if(0x4018 <= addr && addr <= 0x401F){
        // APU and I/O test registers
        // TODO: Implement
    }
    else if(0x4020 <= addr && addr <= 0x5FFF){
        // Cartridge space (expansion ROM)
        // TODO: Handle if needed
    }
    else if(0x6000 <= addr && addr <= 0x7FFF){
        // Cartridge RAM
        // TODO: Handle if needed
    }
    else if(0x8000 <= addr && addr <= 0xFFFF){
        // Cartridge PRG ROM (read-only, but some mappers allow writes)
        // TODO: Handle mapper writes if needed
    }

    return;
}