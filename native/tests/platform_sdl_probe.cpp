// Linux/macOS only (tools/quality/run.py, case sdl-seam): linked with the SDL3 side of the platform seam
// (mk5_window_sdl.cpp, mk5_audio_output_sdl.cpp) and the static SDL3, so every SDL symbol the games use must resolve;
// on macOS that proves the framework list. Runs headless on the dummy video and audio drivers.
#include <SDL3/SDL.h>
#include <cstdio>

int main() {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    const int version = SDL_GetVersion();
    std::printf("SDL %d.%d.%d video=%s audio=%s\n", SDL_VERSIONNUM_MAJOR(version), SDL_VERSIONNUM_MINOR(version),
                SDL_VERSIONNUM_MICRO(version), SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver());
    const bool pinned = version == SDL_VERSIONNUM(3, 4, 22);
    SDL_Quit();
    return pinned ? 0 : 2;
}
