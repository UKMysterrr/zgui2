// SPDX-License-Identifier: MIT
#include "zgui_impl_sdl2_opengl.hh"

#include <iostream>
#include <stdexcept>

namespace {
    using namespace zgui;
    using zgui::sdl2_opengl::SDL2Input;

    void check(bool condition, int line) {
        if (!condition)
            throw std::runtime_error("check failed at line " + std::to_string(line));
    }
#define CHECK(condition) check((condition), __LINE__)

    class TestGraphics final : public Graphics {
    public:
        std::vector<Vertex> submitted;
        Point picker_title{};
        void draw() override {}
        void reset() override { submitted.clear(); }
        void set_clip_rect(int, int, int, int) override {}
        void reset_clip_rect() override {}
        void draw_text(const std::string& value, Point position, Color) override {
            if (value == "Color picker")
                picker_title = position;
        }
        float measure_text_width(const std::string& text) const override {
            return static_cast<float>(text.size()) * 8.f;
        }
        Point viewport_size() const override { return {300.f, 240.f}; }
    protected:
        using Graphics::append_geometry;
        void append_geometry(const Vertex* vertices, std::size_t count) override {
            submitted.insert(submitted.end(), vertices, vertices + count);
        }
    };

    void key(SDL2Input& input, SDL_Keycode code, Uint16 modifiers = KMOD_NONE) {
        SDL_Event event{};
        event.type = SDL_KEYDOWN;
        event.key.keysym.sym = code;
        event.key.keysym.mod = modifiers;
        input.process_event(event);
        event.type = SDL_KEYUP;
        input.process_event(event);
    }

    void text(SDL2Input& input, const char* value) {
        SDL_Event event{};
        event.type = SDL_TEXTINPUT;
        SDL_strlcpy(event.text.text, value, sizeof(event.text.text));
        input.process_event(event);
    }

    void run() {
        CHECK(SDL_Init(SDL_INIT_VIDEO) == 0);
        auto graphics = std::make_shared<TestGraphics>();
        auto input = std::make_shared<SDL2Input>();
        core::initialize(graphics, input);
        {
            WindowManager manager;
            auto window = std::make_shared<Window>("test");
            window->set_size({280.f, 220.f});
            auto tabs = std::make_shared<TabBar>();
            tabs->set_position({0.f, 20.f});
            tabs->set_size({280.f, 190.f});
            window->add_child(tabs);
            auto page = tabs->add_tab("one");
            auto hidden = tabs->add_tab("two");
            std::string first = "hello";
            std::string second;
            std::string hidden_value;
            auto first_input = std::make_shared<TextInput>(first);
            auto second_input = std::make_shared<TextInput>(second);
            auto hidden_input = std::make_shared<TextInput>(hidden_value);
            first_input->set_position({10.f, 10.f});
            second_input->set_position({10.f, 40.f});
            hidden_input->set_position({10.f, 10.f});
            for (const auto& widget : {first_input, second_input, hidden_input})
                widget->set_size({120.f, 22.f});
            page->add_child(first_input);
            page->add_child(second_input);
            hidden->add_child(hidden_input);
            int binding = 42;
            auto bind = std::make_shared<KeyBind>("key", binding);
            bind->set_position({10.f, 70.f});
            bind->set_size({120.f, 22.f});
            page->add_child(bind);
            manager.add_window(window);

            first_input->handle_mouse_press({120.f, 58.f});
            graphics->reset();
            first_input->draw();
            CHECK(graphics->submitted.size() >= 6);
            CHECK(graphics->submitted[graphics->submitted.size() - 6].position.x ==
                  first_input->get_absolute_position().x + 3.f + 40.f + 2.f);

            input->begin_frame();
            key(*input, SDLK_LEFT);
            text(*input, "X");
            manager.update();
            CHECK(first == "hellXo");

            input->begin_frame();
            key(*input, SDLK_a, KMOD_CTRL);
            text(*input, "new");
            manager.update();
            CHECK(first == "new");

            input->begin_frame();
            key(*input, SDLK_LEFT, KMOD_SHIFT);
            key(*input, SDLK_c, KMOD_CTRL);
            manager.update();
            input->begin_frame();
            key(*input, SDLK_c, KMOD_CTRL);
            manager.update();
            CHECK(input->clipboard_text() == std::optional<std::string>("w"));
            input->begin_frame();
            key(*input, SDLK_v, KMOD_CTRL);
            manager.update();
            CHECK(first == "new");
            input->begin_frame();
            key(*input, SDLK_a, KMOD_CTRL);
            manager.update();
            input->begin_frame();
            key(*input, SDLK_x, KMOD_CTRL);
            manager.update();
            CHECK(first.empty() && input->clipboard_text() == std::optional<std::string>("new"));
            CHECK(input->set_clipboard_text("a\nb\xC3\xA9"));
            input->begin_frame();
            key(*input, SDLK_v, KMOD_CTRL);
            manager.update();
            CHECK(first == "ab");
            input->begin_frame();
            key(*input, SDLK_LEFT, KMOD_SHIFT);
            manager.update();
            input->begin_frame();
            key(*input, SDLK_DELETE);
            manager.update();
            CHECK(first == "a");

            input->begin_frame();
            key(*input, SDLK_TAB);
            manager.update();
            CHECK(core::focused_text_input == second_input.get());
            input->begin_frame();
            text(*input, "password");
            manager.update();
            CHECK(second == "password");
            second_input->set_password_mode(true);
            input->begin_frame();
            key(*input, SDLK_a, KMOD_CTRL);
            manager.update();
            input->begin_frame();
            key(*input, SDLK_x, KMOD_CTRL);
            manager.update();
            CHECK(second == "password" && input->clipboard_text() == std::optional<std::string>("a\nb\xC3\xA9"));
            input->begin_frame();
            key(*input, SDLK_TAB);
            manager.update();
            CHECK(core::focused_text_input == first_input.get());
            input->begin_frame();
            key(*input, SDLK_TAB, KMOD_SHIFT);
            manager.update();
            CHECK(core::focused_text_input == second_input.get());

            auto overlay = std::make_shared<UIElement>();
            manager.show_overlay(overlay);
            input->begin_frame();
            key(*input, SDLK_ESCAPE);
            manager.update();
            CHECK(manager.escape_consumed() && !manager.has_overlays());
            bind->handle_mouse_press({20.f, 120.f});
            CHECK(bind->is_listening());
            input->begin_frame();
            key(*input, SDLK_ESCAPE);
            manager.update();
            CHECK(manager.escape_consumed() && !bind->is_listening() && binding == 42);
            bind->handle_mouse_press({20.f, 120.f});
            input->begin_frame();
            key(*input, SDLK_TAB);
            manager.update();
            CHECK(!bind->is_listening() && binding == SDLK_TAB);
            input->begin_frame();
            key(*input, SDLK_ESCAPE);
            manager.update();
            CHECK(!manager.escape_consumed());
            core::focused_text_input = nullptr;
            input->begin_frame();
            text(*input, "stale");
            manager.update();
            first_input->handle_mouse_press({120.f, 58.f});
            input->begin_frame();
            manager.update();
            CHECK(first == "a");

            Color color(100, 120, 140);
            ColorSwatch swatch(color);
            swatch.set_position({260.f, 190.f});
            swatch.set_size({40.f, 22.f});
            CHECK(swatch.handle_mouse_press({290.f, 200.f}));
            CHECK(manager.has_overlays());
            manager.draw();
            CHECK(graphics->picker_title.x == 44.f && graphics->picker_title.y == 31.f);
        }
        core::shutdown();
        SDL_Quit();
    }
}

int main() {
    try {
        run();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
