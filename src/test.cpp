#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include "Bus.h"
#include <cstdarg>
#include <raylib.h>
#include "cartridge.h"
#include <cstring>
#include <string>
#include "p6502.h"
#include "ppu.h"

int main() {
    const int screenWidth = 512;  // Scale 2x
    const int screenHeight = 480;

    InitWindow(screenWidth, screenHeight, "NES Emulator - Donkey Kong");
    SetTargetFPS(60);

    // --- Setup PPU and Cartridge ---
    std::string nes_game = "Donkey Kong (World) (Rev 1).nes";
    Cartridge* cartridge = new Cartridge(nes_game);
    Bus* bus = new Bus();
    bus->cartridge = cartridge;
    bus->ppu.connect_cartridge(cartridge);

    // Initialize CPU
    P6502 cpu(bus);
    cpu.reset();

    // --- Create NES texture ---
    Image nes_image = GenImageColor(256, 240, BLANK);  // blank image
    Texture2D nes_texture = LoadTextureFromImage(nes_image);
    UnloadImage(nes_image); // image no longer needed

    // --- Main loop ---
    while (!WindowShouldClose()) {

        // --- Run CPU & PPU for some cycles ---
        for (int i = 0; i < 100; i++) {
            cpu.cycle();
            bus->ppu.cycle();
            bus->ppu.cycle();
            bus->ppu.cycle();
        }

        // --- Generate background frame ---
        bus->ppu.generate_background();

        // --- Update NES texture efficiently ---
        UpdateTexture(nes_texture, bus->ppu.frame_buffer);

        // --- Draw ---
        BeginDrawing();
        ClearBackground(BLACK);

        // Draw NES texture scaled
        DrawTextureEx(nes_texture, {0,0}, 0.0f, 2.0f, WHITE);

        EndDrawing();
    }

    // Cleanup
    UnloadTexture(nes_texture);
    CloseWindow();

    return 0;
}



