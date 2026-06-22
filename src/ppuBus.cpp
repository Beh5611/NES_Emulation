#include "ppuBus.h"
#include "cartridge.h"

PPUBus::PPUBus(Cartridge* cart, uint8_t* vram_ptr, uint8_t* palette_ptr) 
    : cartridge(cart), vram(vram_ptr), palette_ram(palette_ptr) {
}

uint8_t PPUBus::read(uint16_t addr) {
    addr &= 0x3FFF;  // Mirror to 16KB
    
    // Pattern tables: $0000-$1FFF (CHR ROM from cartridge)
    if (addr <= 0x1FFF) {
        return cartridge->ppu_read(addr);
    }
    // Name tables: $2000-$2FFF (mirrored to $3000-$3EFF)
    else if (addr >= 0x2000 && addr <= 0x3EFF) {
        // Mirror nametables - map $2000-$3EFF to $2000-$2FFF
        addr &= 0x0FFF;  // Get offset within nametable (0-$FFF)
        
        // Map to vram array (vram stores $2000-$2FFF, which is 3KB)
        if (addr < 0x1000) {  // $2000-$2FFF range
            return vram[addr];
        }
        return 0x00;
    }
    // Palette: $3F00-$3FFF
    else if (addr >= 0x3F00 && addr <= 0x3FFF) {
        addr &= 0x001F;  // Mirror every 32 bytes
        if (addr == 0x0010 || addr == 0x0014 || addr == 0x0018 || addr == 0x001C) {
            addr -= 0x0010;  // Mirror $3F10/$3F14/$3F18/$3F1C to $3F00/$3F04/$3F08/$3F0C
        }
        return palette_ram[addr];
    }
    
    return 0x00;
}

void PPUBus::write(uint16_t addr, uint8_t data) {
    addr &= 0x3FFF;  // Mirror to 16KB
    
    // Pattern tables: $0000-$1FFF (read-only CHR ROM, but some carts have CHR RAM)
    if (addr <= 0x1FFF) {
        // For CHR RAM carts, this would write to cartridge
        // For now, we'll ignore writes to CHR ROM
        return;
    }
    // Name tables: $2000-$2FFF (mirrored to $3000-$3EFF)
    else if (addr >= 0x2000 && addr <= 0x3EFF) {
        // Mirror nametables - map $2000-$3EFF to $2000-$2FFF
        // Addresses $2000-$2FFF map directly, $3000-$3EFF mirror to $2000-$2FFF
        addr &= 0x0FFF;  // Get offset within nametable (0-$FFF)
        // Now addr is 0-$FFF, which directly maps to vram[0-0xFFF]
        vram[addr] = data;
    }
    // Palette: $3F00-$3FFF
    else if (addr >= 0x3F00 && addr <= 0x3FFF) {
        addr &= 0x001F;  // Mirror every 32 bytes
        if (addr == 0x0010 || addr == 0x0014 || addr == 0x0018 || addr == 0x001C) {
            addr -= 0x0010;  // Mirror $3F10/$3F14/$3F18/$3F1C to $3F00/$3F04/$3F08/$3F0C
        }
        palette_ram[addr] = data;
    }
}
