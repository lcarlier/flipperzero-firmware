#include "framebuffer.h"
#include "host_backend.h"

#include <SDL.h>
#include <SDL_opengl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>

#include <array>
#include <cstdio>
#include <cstring>

static bool map_key(SDL_Keycode key, HostKey* result) {
    switch(key) {
    case SDLK_UP: *result = HostKeyUp; break;
    case SDLK_DOWN: *result = HostKeyDown; break;
    case SDLK_RIGHT: *result = HostKeyRight; break;
    case SDLK_LEFT: *result = HostKeyLeft; break;
    case SDLK_RETURN: case SDLK_KP_ENTER: *result = HostKeyOk; break;
    case SDLK_ESCAPE: case SDLK_BACKSPACE: *result = HostKeyBack; break;
    default: return false;
    }
    return true;
}

int main(int argc, char** argv) {
    bool smoke = false;
    HostApplication application = HostApplicationDesktop;
    for(int i = 1; i < argc; ++i) {
        if(std::strcmp(argv[i], "--smoke") == 0) {
            smoke = true;
        } else if(std::strcmp(argv[i], "--app") == 0 && i + 1 < argc) {
            const char* name = argv[++i];
            if(std::strcmp(name, "desktop") == 0) {
                application = HostApplicationDesktop;
            } else if(std::strcmp(name, "menu") == 0) {
                application = HostApplicationMenu;
            } else if(std::strcmp(name, "view-dispatcher") == 0) {
                application = HostApplicationViewDispatcher;
            } else if(std::strcmp(name, "number-input") == 0) {
                application = HostApplicationNumberInput;
            } else {
                std::fprintf(stderr, "Unknown application: %s\n", name);
                return 1;
            }
        } else {
            std::fprintf(stderr, "Usage: %s [--app desktop|menu|view-dispatcher|number-input] [--smoke]\n", argv[0]);
            return 1;
        }
    }
    HostGui* host = host_gui_start(application);
    if(host_gui_application_finished(host)) {
        host_gui_stop(host);
        return 1;
    }
    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        host_gui_stop(host);
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window* window = SDL_CreateWindow(
        "Flipper GUI host",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        720,
        480,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if(!window) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        SDL_Quit();
        host_gui_stop(host);
        return 1;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if(!context) {
        std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        host_gui_stop(host);
        return 1;
    }
    SDL_GL_SetSwapInterval(1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    if(!ImGui_ImplSDL2_InitForOpenGL(window, context)) {
        std::fputs("Failed to initialize Dear ImGui SDL2 backend\n", stderr);
        ImGui::DestroyContext();
        SDL_GL_DeleteContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        host_gui_stop(host);
        return 1;
    }
    if(!ImGui_ImplOpenGL3_Init("#version 150")) {
        std::fputs("Failed to initialize Dear ImGui OpenGL backend\n", stderr);
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        SDL_GL_DeleteContext(context);
        SDL_DestroyWindow(window);
        SDL_Quit();
        host_gui_stop(host);
        return 1;
    }

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    host_gui::Framebuffer framebuffer{};
    std::array<HostKey, SDL_NUM_SCANCODES> held_keys;
    held_keys.fill(HostKeyCount);
    std::array<unsigned, HostKeyCount> held_counts{};
    bool running = true;
    unsigned frame = 0;
    while(running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            ImGui_ImplSDL2_ProcessEvent(&event);
            if(event.type == SDL_QUIT ||
               (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_CLOSE &&
                event.window.windowID == SDL_GetWindowID(window))) {
                running = false;
            } else if(event.type == SDL_WINDOWEVENT &&
                      event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                host_gui_release_keys(host);
                held_keys.fill(HostKeyCount);
                held_counts.fill(0);
            } else if(event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                const SDL_Scancode scancode = event.key.keysym.scancode;
                if(scancode < 0 || scancode >= SDL_NUM_SCANCODES) continue;
                HostKey& held = held_keys[scancode];
                if(event.type == SDL_KEYUP && held != HostKeyCount) {
                    if(--held_counts[held] == 0) {
                        host_gui_key(host, held, false, SDL_GetTicks64());
                    }
                    held = HostKeyCount;
                } else if(event.type == SDL_KEYDOWN && !event.key.repeat &&
                          held == HostKeyCount && !ImGui::GetIO().WantCaptureKeyboard) {
                    HostKey key;
                    if(map_key(event.key.keysym.sym, &key)) {
                        held = key;
                        if(held_counts[key]++ == 0) {
                            host_gui_key(host, key, true, SDL_GetTicks64());
                        }
                    }
                }
            }
        }
        host_gui_tick(host, SDL_GetTicks64());
        host_gui_copy_frame(host, framebuffer.data(), framebuffer.size());
        const auto pixels = host_gui::convert_framebuffer(framebuffer);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            host_gui::width,
            host_gui::height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            pixels.data());

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        ImGui::Begin("Display");
        ImGui::Text("Arrows: navigate | Enter: OK | Escape: Back");
        ImGui::Image(
            static_cast<ImTextureID>(texture),
            ImVec2(host_gui::width * 4.0f, host_gui::height * 4.0f));
        ImGui::End();
        ImGui::Render();
        int width = 0;
        int height = 0;
        SDL_GL_GetDrawableSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.15f, 0.15f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(window);
        if(smoke && ++frame == 3) running = false;
        if(!smoke) ++frame;
        if(host_gui_application_finished(host)) running = false;
    }
    int32_t app_result = host_gui_stop(host);
    glDeleteTextures(1, &texture);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return app_result == 0 ? 0 : 1;
}
