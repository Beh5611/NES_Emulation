#include "ppu.h"
#include "ppuBus.h"
#include "cartridge.h"
#include <cstring>

PPU::PPU(){
    // set internal registers initial state
    v = 0x0000;
    t = 0x0000;
    x = 0x00;
    w = 0x00;

    // set external registers initial state
    ppu_ctrl.flags = 0x0000;
    ppu_mask.flags = 0x0000;
    ppu_status.flags = 0x00;
    oam_addr = 0x00;
    
    ppu_gen_latch = 0;
    ppu_scroll = 0x0000;
    ppu_addr = 0x0000;
    ppu_data = 0x00;
    
    oam_data = 0;
    oam_dma = 0;
    cycles = 0;

    tile_index = 0;
    attr_byte = 0;
    pattern_low = 0;
    pattern_high = 0;

    // Initialize shift registers
    bg_pattern_shift_low = 0;
    bg_pattern_shift_high = 0;
    bg_attr_shift_low = 0;
    bg_attr_shift_high = 0;

    // Initialize arrays
    memset(vram, 0, sizeof(vram));
    memset(spr_ram, 0, sizeof(spr_ram));
    memset(palette_ram, 0, sizeof(palette_ram));
    
    // Initialize palette with default NES values
    // Background palettes: $3F00, $3F04, $3F08, $3F0C
    palette_ram[0x00] = 0x0F;  // Universal background
    palette_ram[0x01] = 0x30;  // Background palette 0
    palette_ram[0x02] = 0x30;
    palette_ram[0x03] = 0x30;
    palette_ram[0x04] = 0x0F;  // Background palette 1
    palette_ram[0x05] = 0x30;
    palette_ram[0x06] = 0x30;
    palette_ram[0x07] = 0x30;
    palette_ram[0x08] = 0x0F;  // Background palette 2
    palette_ram[0x09] = 0x30;
    palette_ram[0x0A] = 0x30;
    palette_ram[0x0B] = 0x30;
    palette_ram[0x0C] = 0x0F;  // Background palette 3
    palette_ram[0x0D] = 0x30;
    palette_ram[0x0E] = 0x30;
    palette_ram[0x0F] = 0x30;
    
    ppu_bus = nullptr;
    cartridge = nullptr;
}

void PPU::connect_cartridge(Cartridge* cart) {
    cartridge = cart;
    ppu_bus = new PPUBus(cart, vram, palette_ram);
}

void PPU::cycle() {
    // Increment the cycle counter
    cycles++;

    // Calculate current scanline (0-261)
    int scanline = cycles / 341;
    int cycle_in_line = cycles % 341; // 0-340
   


    // -----------------------------
    // 1. VBlank handling
    // -----------------------------
    if (scanline == 241 && cycle_in_line == 1) {
        // Enter VBlank
        ppu_status.flags |= 0x80; // set VBlank flag
        // NMI triggering is handled outside
    }

    if (scanline == 261 && cycle_in_line == 1) {
        // Pre-render scanline: clear VBlank and Sprite 0 Hit
        ppu_status.flags &= ~0x80; // clear VBlank
        ppu_status.flags &= ~0x40; // clear Sprite 0 Hit
    }

    // -----------------------------
    // 2. Visible scanlines + pre-render
    // -----------------------------
    bool rendering_scanline = (scanline <= 239 || scanline == 261);
    if (rendering_scanline) {

        // -----------------------------
        // 2a. Background fetch / tile pipeline
        // -----------------------------
        if (cycle_in_line >= 1 && cycle_in_line <= 256) {
            // Each 8-cycle block is one tile fetch
            int tile_cycle = (cycle_in_line - 1) % 8;

            switch (tile_cycle) {
                case 1: {
                    // Fetch Name Table byte
                    uint16_t name_table_addr = 0x2000 | (v & 0x0FFF);
                    if (ppu_bus) {
                        tile_index = ppu_bus->read(name_table_addr);
                    }
                    break;
                }
                case 3: {
                    // Fetch Attribute Table byte
                    // Attribute table is at $23C0-$23FF in each nametable
                    uint16_t attr_table_base = 0x23C0 | (v & 0x0C00);  // Nametable base
                    uint16_t attr_offset = ((v >> 4) & 0x38) | ((v >> 2) & 0x07);  // Tile position in 32x30 grid
                    uint16_t attr_addr = attr_table_base | attr_offset;
                    if (ppu_bus) {
                        attr_byte = ppu_bus->read(attr_addr);
                    }
                    // Extract 2-bit palette for this tile's quadrant
                    uint8_t tile_x = (v >> 2) & 0x07;  // Which 2x2 tile block (0-7)
                    uint8_t tile_y = (v >> 7) & 0x07;  // Which 2x2 tile block (0-7)
                    uint8_t quadrant = ((tile_y & 0x02) << 1) | (tile_x & 0x02);
                    attr_byte = (attr_byte >> (quadrant * 2)) & 0x03;
                    break;
                }
                case 5: {
                    // Fetch Pattern Table Low byte
                    uint16_t fine_y = (v >> 12) & 0x7;
                    uint16_t pattern_addr = (ppu_ctrl.B ? 0x1000 : 0x0000) + tile_index * 16 + fine_y;
                    if (ppu_bus) {
                        pattern_low = ppu_bus->read(pattern_addr);
                    }
                    break;
                }
                case 7: {
                    // Fetch Pattern Table High byte
                    uint16_t fine_y = (v >> 12) & 0x7;
                    uint16_t pattern_addr = (ppu_ctrl.B ? 0x1000 : 0x0000) + tile_index * 16 + fine_y + 8;
                    if (ppu_bus) {
                        pattern_high = ppu_bus->read(pattern_addr);
                    }
                    break;
                }
            }
            // put the pixels into the shift_registers

            if (tile_cycle == 7) {
                // Shift registers shift left every cycle, so we load into the lower bits
                // Load new tile pattern bytes into the lower 8 bits of the shift registers
                bg_pattern_shift_low  = (bg_pattern_shift_low << 8) | pattern_low;
                bg_pattern_shift_high = (bg_pattern_shift_high << 8) | pattern_high;

                // Attribute byte contains 2-bit palette index (0-3)
                // Expand to 8 bits: each bit represents palette bit 0 or 1 for that pixel
                uint8_t pal_bit0 = (attr_byte & 0x01) ? 0xFF : 0x00;
                uint8_t pal_bit1 = (attr_byte & 0x02) ? 0xFF : 0x00;

                bg_attr_shift_low  = (bg_attr_shift_low << 8) | pal_bit0;
                bg_attr_shift_high = (bg_attr_shift_high << 8) | pal_bit1;
            }


            // -----------------------------
            // Increment horizontal (coarse X) every 8 cycles
            // -----------------------------
            if (tile_cycle == 7) {
                if ((v & 0x001F) == 31) {
                    // Wrap coarse X, switch horizontal nametable
                    v &= ~0x001F;    // coarse X = 0
                    v ^= 0x0400;     // toggle horizontal nametable bit
                } else {
                    v += 1;          // increment coarse X
                }

            }
        }

        // -----------------------------
        // 2b. End of visible line: increment vertical / fine Y
        // -----------------------------
        if (cycle_in_line == 256) {
            // Increment fine Y
            if ((v & 0x7000) != 0x7000) {
                v += 0x1000; // fine Y += 1
            } else {
                v &= ~0x7000; // fine Y = 0
                int y = (v & 0x03E0) >> 5; // coarse Y
                if (y == 29) {
                    y = 0;
                    v ^= 0x0800; // switch vertical nametable
                } else if (y == 31) {
                    y = 0; // overflow, no nametable switch
                } else {
                    y++;
                }
                v = (v & ~0x03E0) | (y << 5);
            }
        }

        // -----------------------------
        // 2c. Cycle 257: horizontal scroll copy
        // -----------------------------
        if (cycle_in_line == 257) {
            // Copy coarse X and horizontal nametable from t -> v
            v = (v & 0x7BE0) | (t & 0x041F);
        }

        // -----------------------------
        // 2d. Cycles 321–336: prefetch next scanline
        // -----------------------------
        if (cycle_in_line >= 321 && cycle_in_line <= 336) {
            // Fetch two tiles of next scanline (same pattern as above)
            // repeat name/attribute/pattern fetches into next scanline latches
            // TODO: Implement prefetch logic
        }

        // -----------------------------
        // 2e. Cycles 337–340: dummy fetches
        // -----------------------------
        if (cycle_in_line >= 337 && cycle_in_line <= 340) {
            // Fetch ignored name table bytes to keep alignment
        }
    }

    // -----------------------------
    // 3. End of frame
    // -----------------------------
    if (cycles >= 262 * 341) {
        cycles = 0; // wrap to start of new frame
    }
}

// setting a particular bit 
// k = 0010 0000
 //    0000 1000
// k |= (1 << 4);  
// ppu contains 8 registers exposed to the cpu memory
uint8_t PPU::read(uint16_t addr){  
    // check addr values between 0-7 to see which register is being reference 
    // beteen $2000- $2007
    uint8_t mirrored_addr = addr & 0x0007;
    switch (mirrored_addr){
        case 2:
            {
                w = 0;
                uint8_t value = ppu_status.flags;
                ppu_status.flags &= ~0x80;  // clear VBlank
                return value;
            }
        case 4:  // OAMDATA ($2004)
        {
            return spr_ram[oam_addr];
        }

        case 7:  // PPUDATA ($2007)
        {   
            // return value of previous contents
            // returns value of read buffer 
            // updated on every ppudata read 
            // 1. store prev value from read buffer, 
            // 2. update read buffer with new value read
            // 3. return prev value that was stored
            uint8_t read_buffer = ppu_data;
            
            if (ppu_bus) {
                if(v < 0x3F00){
                    ppu_data = ppu_bus->read(v);
                }
                else{
                    // Palette reads are immediate
                    read_buffer = ppu_bus->read(v);
                    ppu_data = ppu_bus->read(v - 0x1000);  // Buffer from mirrored nametable
                }
            }
            
            v += (ppu_ctrl.I ? 32 : 1);
            v &= 0x3FFF;
            return read_buffer;
        }
    }

    return 0x00;

}

void PPU::write(uint16_t addr, uint8_t data){
    uint8_t mirrored_addr = addr & 0x0007;
    switch(mirrored_addr){
        case 0:  // PPUCTRL ($2000)
        {
            ppu_ctrl.flags = data;
            // Update t register nametable bits
            t = (t & 0xF3FF) | ((data & 0x03) << 10);
            break;
        }
        
        case 1:  // PPUMASK ($2001)
        {
            ppu_mask.flags = data;
            break;
        }
        
        case 2:  // PPUSTATUS ($2002) - read-only
        {
            break;
        }
        
        case 3:  // OAMADDR ($2003)
        {
            oam_addr = data;
            break;
        }
        
        case 4:  // OAMDATA ($2004)
        {
            spr_ram[oam_addr] = data;
            oam_addr++;
            break;
        }
        
        case 5:  // PPUSCROLL ($2005)
        {
            if (w == 0) {
                // First write: fine X scroll (lower 3 bits) and coarse X (upper 5 bits)
                t = (t & 0xFFE0) | (data >> 3);  // coarse X
                x = data & 0x07;  // fine X
                w = 1;
            } else {
                // Second write: fine Y scroll (lower 3 bits) and coarse Y (upper 5 bits)
                t = (t & 0x8C1F) | ((data & 0x07) << 12);  // fine Y
                t = (t & 0xFC1F) | ((data & 0xF8) << 2);   // coarse Y
                w = 0;
            }
            break;
        }
        
        case 6:  // PPUADDR ($2006)
        {
            if (w == 0) {
                // First write: upper byte
                t = (t & 0x00FF) | ((data & 0x3F) << 8);
                w = 1;
            } else {
                // Second write: lower byte
                t = (t & 0xFF00) | data;
                v = t;  // Copy t to v
                w = 0;
            }
            break;
        }
        
        case 7:  // PPUDATA ($2007)
        {
            if (ppu_bus) {
                ppu_bus->write(v, data);
            }
            v += (ppu_ctrl.I ? 32 : 1);
            v &= 0x3FFF;
            break;
        }
    }
}


Color PPU::get_palette_color(uint8_t palette_index) {
    // palette_index is 0-63, directly maps to NES color
    // Clamp to valid range
    palette_index &= 0x3F;
    
    // Standard NES palette RGB values
    static const uint8_t nes_rgb[64][3] = {
        {0x75, 0x75, 0x75}, {0x27, 0x1B, 0x8F}, {0x00, 0x00, 0xAB}, {0x47, 0x00, 0x9F},
        {0x8F, 0x00, 0x77}, {0xAB, 0x00, 0x13}, {0xA7, 0x00, 0x00}, {0x7F, 0x0B, 0x00},
        {0x43, 0x2F, 0x00}, {0x00, 0x47, 0x00}, {0x00, 0x51, 0x00}, {0x00, 0x3F, 0x17},
        {0x1B, 0x3F, 0x5F}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
        {0xBC, 0xBC, 0xBC}, {0x00, 0x73, 0xEF}, {0x23, 0x3B, 0xEF}, {0x83, 0x00, 0xF3},
        {0xBF, 0x00, 0xBF}, {0xE7, 0x00, 0x5B}, {0xDB, 0x2B, 0x00}, {0xCB, 0x4F, 0x0F},
        {0x8B, 0x73, 0x00}, {0x00, 0x97, 0x00}, {0x00, 0xAB, 0x00}, {0x00, 0x93, 0x3B},
        {0x00, 0x83, 0x8B}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
        {0xFF, 0xFF, 0xFF}, {0x3F, 0xBF, 0xFF}, {0x5F, 0x97, 0xFF}, {0xA7, 0x8B, 0xFD},
        {0xF7, 0x7B, 0xFF}, {0xFF, 0x77, 0xB7}, {0xFF, 0x77, 0x63}, {0xFF, 0x9F, 0x3B},
        {0xF3, 0xBF, 0x3F}, {0x83, 0xD3, 0x13}, {0x4F, 0xDF, 0x4B}, {0x58, 0xF8, 0x98},
        {0x00, 0xEB, 0xDB}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00},
        {0xFF, 0xFF, 0xFF}, {0xAB, 0xE7, 0xFF}, {0xC7, 0xD7, 0xFF}, {0xD7, 0xCB, 0xFF},
        {0xFF, 0xC7, 0xFF}, {0xFF, 0xC7, 0xDB}, {0xFF, 0xBF, 0xB3}, {0xFF, 0xDB, 0xAB},
        {0xFF, 0xE7, 0xA3}, {0xE3, 0xFF, 0xA3}, {0xAB, 0xF3, 0xBF}, {0xB3, 0xFF, 0xCF},
        {0x9F, 0xFF, 0xF3}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}, {0x00, 0x00, 0x00}
    };
    
    uint8_t color_idx = palette_index & 0x3F;
    return (Color){nes_rgb[color_idx][0], nes_rgb[color_idx][1], nes_rgb[color_idx][2], 255};
}

void PPU::generate_background() {
    if (!ppu_bus) return;

    const int screen_width = 256;
    const int screen_height = 240;
    const int tile_width = 8;
    const int tile_height = 8;

    // Clear framebuffer with universal background color ($3F00)
    Color bg_color = get_palette_color(ppu_bus->read(0x3F00));
    for (int i = 0; i < screen_width * screen_height; i++) {
        frame_buffer[i] = bg_color;
    }

    // Base nametable address from PPUCTRL
    uint16_t nametable_base = 0x2000 | ((ppu_ctrl.Ny << 11) & 0x0800) | ((ppu_ctrl.Nx << 10) & 0x0400);

    // Pattern table for background
    uint16_t pattern_base = (ppu_ctrl.B ? 0x1000 : 0x0000);

    // Loop through 32x30 tiles
    for (int ty = 0; ty < 30; ty++) {
        for (int tx = 0; tx < 32; tx++) {
            uint16_t nt_addr = nametable_base + ty * 32 + tx;
            uint8_t tile_index = ppu_bus->read(nt_addr);

            // Attribute table
            uint16_t attr_base = (nametable_base & 0x0C00) | 0x03C0; // $23C0-$23FF
            uint8_t attr_x = tx / 4;
            uint8_t attr_y = ty / 4;
            uint16_t attr_addr = attr_base + attr_y * 8 + attr_x;
            uint8_t attr_byte = ppu_bus->read(attr_addr);

            // Determine quadrant for 2x2 tiles
            uint8_t qx = (tx % 4) / 2;
            uint8_t qy = (ty % 4) / 2;
            uint8_t quadrant = (qy << 1) | qx; // 0-3
            uint8_t palette_index = (attr_byte >> (quadrant * 2)) & 0x03; // 0-3

            // Draw each pixel in tile
            for (int py = 0; py < tile_height; py++) {
                uint16_t pat_addr_low  = pattern_base + tile_index * 16 + py;
                uint16_t pat_addr_high = pat_addr_low + 8;
                uint8_t plane_low  = ppu_bus->read(pat_addr_low);
                uint8_t plane_high = ppu_bus->read(pat_addr_high);

                for (int px = 0; px < tile_width; px++) {
                    uint8_t bit0 = (plane_low >> (7 - px)) & 0x01;
                    uint8_t bit1 = (plane_high >> (7 - px)) & 0x01;
                    uint8_t pixel_value = (bit1 << 1) | bit0; // 0-3

                    uint16_t palette_addr;
                    if (pixel_value == 0) {
                        palette_addr = 0x3F00; // universal background
                    } else {
                        // background palettes: $3F01-$3F0F
                        palette_addr = 0x3F00 + palette_index * 4 + pixel_value;

                        // mirror $3F10/$3F14/$3F18/$3F1C
                        if (palette_addr >= 0x3F10 && (palette_addr & 0x03) == 0) {
                            palette_addr -= 0x10;
                        }
                    }

                    uint8_t color_index = ppu_bus->read(palette_addr);
                    Color color = get_palette_color(color_index);

                    int screen_x = tx * 8 + px;
                    int screen_y = ty * 8 + py;
                    if (screen_x < screen_width && screen_y < screen_height) {
                        frame_buffer[screen_y * screen_width + screen_x] = color;
                    }
                }
            }
        }
    }
}



// mental model of how all the ppu nametables, ppu pattern tables,
// ppu attribute tables


// ppu name tables 
// 32x30 grid of indexes into the pattern table


// pattern tables
// contains the shape of each background tile and sprite
// have to look at the 16 bytes, make them into 2 
// separate planes and then use the low 8 bytes and high 8 bytes
// to make 2 bit planes

// example
//    0-7: 18 38 18 18 18 18 7E 00
//    8-F: 00 00 00 00 00 00 00 00

// 18 : 0 0 0 1 1 0 0 0 
// 38 : 0 0 1 1 1 0 0 0 
// 18 : 0 0 0 1 1 0 0 0 
// 18 : 0 0 0 1 1 0 0 0 
// 18 : 0 0 0 1 1 0 0 0 
// 18 : 0 0 0 1 1 0 0 0 
// 7E : 0 1 1 1 1 1 1 0
// 00 : 0 0 0 0 0 0 0 0


// Note that the above using the indexes to the pattern table
// generate the number 1. Similarly the other 8x8 byte table that is 
// made is just in the same light but its all 0s as of now
