#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lvgl.h>
#include "module.hpp"
#include "audio.hpp"
#include <deque>
#include <iostream>
#include <iterator>
#include <mutex>
#include <stdexcept>

namespace {
lv_color_t rgb565(unsigned c) {
    return lv_color_make(((c>>11)&31)*255/31, ((c>>5)&63)*255/63, (c&31)*255/31);
}

void place(lv_obj_t *obj, int x, int y, int w, int h) {
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(obj,x,y);
    lv_obj_set_size(obj,w,h);
}

lv_obj_t *label(lv_obj_t *parent, const std::string &caption, int color) {
    auto obj = lv_label_create(parent);
    lv_label_set_text(obj,caption.c_str());
    lv_obj_set_style_text_color(obj,rgb565(color),0);
    lv_obj_set_style_text_font(obj,&lv_font_montserrat_18,0);
    return obj;
}

struct Action {
    const char *input;
    const char *before = nullptr;
    bool keyboard = false;
};

class Display final : public desktop::Backend {
    lv_obj_t *screen;
    SDL_Window *window;
    std::mutex lock;
    std::deque<desktop::Event> pending;
    uint32_t lastTick = 0;
    Audio audio;
    bool testing;
    bool alarm;
    uint32_t armedAt = 0;
    unsigned armedBeeps = 0;
    unsigned step = 0;
    static constexpr Action calculatorActions[] = {
        {"2","= 0"}, {"+"}, {"3"}, {"*"}, {"4"}, {"COMPUTE (=)"}, {"CLEAR","= 14"},
        {"2","= 0",true}, {"^",nullptr,true}, {"3",nullptr,true}, {"=",nullptr,true},
        {"CLEAR","= 8"}, {"X","= 0"}
    };

    static constexpr Action alarmActions[] = {
        {"+10 SEC","TIMER: 00:00"}, {" ","ALARM FIRED! TAP RESET",true},
        {"X","ALARM DISARMED AND RESET"}
    };
    size_t actionCount() const {
        return alarm ? std::size(alarmActions) : std::size(calculatorActions);
    }

    void enqueue(desktop::Event event) {
        std::lock_guard<std::mutex> guard(lock);
        pending.push_back(event);
    }

    // SDL may invoke the filter on another thread. Run guest code only
    // after LVGL has returned to the main loop.
    static int SDLCALL filter(void *context, SDL_Event *event) {
        auto &ui = *static_cast<Display *>(context);
        if (event->type == SDL_QUIT || (event->type == SDL_WINDOWEVENT &&
            event->window.event == SDL_WINDOWEVENT_CLOSE)) {
            ui.enqueue({"quit"});
            return 0;
        }
        if (event->type == SDL_TEXTINPUT) {
            for (unsigned char c : event->text.text) {
                if (!c) break;
                if (c < 128) ui.enqueue({"key",0,c});
            }
            return 0;
        }
        if (event->type == SDL_KEYDOWN) {
            auto key = event->key.keysym.sym;
            if (key == SDLK_ESCAPE) ui.enqueue({"quit"});
            if (key == SDLK_KP_ENTER) key = SDLK_RETURN;
            if (key == SDLK_RETURN || key == SDLK_DELETE || key == SDLK_BACKSPACE)
                ui.enqueue({"key",0,key});
            return 0;
        }
        return 1;
    }

    static void click(lv_event_t *event) {
        auto &ui = *static_cast<Display *>(lv_event_get_user_data(event));
        auto button = lv_event_get_target_obj(event);
        if (lv_obj_has_flag(button,LV_OBJ_FLAG_USER_1)) ui.enqueue({"quit"});
        else ui.enqueue({"click",0,lv_obj_get_x(button),lv_obj_get_y(button)});
    }

    void button(int x,int y,int w,int h,const std::string &title,int bg,int fg,bool close=false) {
        auto obj = lv_button_create(screen);
        place(obj,x,y,w,h);
        lv_obj_set_style_bg_color(obj,rgb565(bg),0);
        lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0);
        lv_obj_set_style_bg_color(obj,rgb565(0x046e),LV_STATE_PRESSED);
        lv_obj_set_style_radius(obj,5,0);
        lv_obj_center(label(obj,title,fg));
        if (close) lv_obj_add_flag(obj,LV_OBJ_FLAG_USER_1);
        lv_obj_add_event_cb(obj,click,LV_EVENT_CLICKED,this);
    }

    void box(int x,int y,int w,int h,int color,bool fill) {
        if (fill) {
            // A repaint replaces the previous objects inside the dirty area.
            lv_obj_update_layout(screen);
            for (int i=int(lv_obj_get_child_count(screen))-1; i>=0; --i) {
                auto child = lv_obj_get_child(screen,i);
                lv_area_t area;
                lv_obj_get_coords(child,&area);
                // A long text run can extend beyond its original panel.
                bool text = lv_obj_check_type(child,&lv_label_class);
                if (area.x1>=x && area.y1>=y && area.x1<x+w && area.y1<y+h &&
                    (text || (area.x2<x+w && area.y2<y+h)))
                    lv_obj_delete(child);
            }
        }
        auto obj = lv_obj_create(screen);
        place(obj,x,y,w,h);
        lv_obj_remove_flag(obj,LV_OBJ_FLAG_CLICKABLE);
        if (fill) {
            lv_obj_set_style_bg_color(obj,rgb565(color),0);
            lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0);
        } else {
            lv_obj_set_style_border_color(obj,rgb565(color),0);
            lv_obj_set_style_border_width(obj,1,0);
        }
    }

    void draw(const std::string &op,const int32_t *a,int,int,const std::string &title) override {
        if (op=="draw_window") {
            lv_obj_clean(screen);
            SDL_SetWindowTitle(window,title.c_str());
            box(a[0],a[1],a[2],a[3],0x10c4,true);
            box(a[0],a[1],a[2],a[3],a[5],false);
            lv_obj_set_pos(label(screen,title,a[5]),a[0]+16,a[1]+14);
            button(a[0]+a[2]-50,a[1]+8,40,32,"X",0x9926,0xffff,true);
        } else if (op=="draw_button") {
            button(a[0],a[1],a[2],a[3],title,a[5],a[6]);
        } else if (op=="draw_text") {
            lv_obj_set_pos(label(screen,title,a[3]),a[0],a[1]);
        } else if (op=="fill_rect" || op=="draw_rect") {
            box(a[0],a[1],a[2],a[3],a[4],op=="fill_rect");
        } else if (op=="play_beep") {
            audio.beep(a[0],a[1]);
        } else {
            throw std::runtime_error("Unsupported LVGL operation " + op);
        }
    }

    void pump(unsigned ms) {
        auto start = SDL_GetTicks();
        do {
            lv_timer_handler();
            SDL_Delay(5);
        } while (SDL_GetTicks()-start < ms);
    }

    void testInput();

    desktop::Event next(int interval) override {
        if (testing) testInput();
        auto start = SDL_GetTicks();
        for (;;) {
            pump(5);
            auto now = SDL_GetTicks();
            std::lock_guard<std::mutex> guard(lock);
            if (!pending.empty()) {
                auto event = pending.front();
                pending.pop_front();
                event.time = now;
                return event;
            }
            if (interval && now-lastTick >= unsigned(interval)) {
                lastTick = now;
                return {"tick",now};
            }
            if (testing && now-start > 2000) throw std::runtime_error("SDL input timed out");
        }
    }

public:
    Display(bool test, bool alarmTest) : testing(test), alarm(alarmTest) {
        SDL_SetMainReady();
        if (testing) SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if (SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
        lv_init();
        auto display = lv_sdl_window_create(1280,720);
        if (!display) throw std::runtime_error("Cannot create LVGL display");
        lv_sdl_window_set_resizeable(display,false);
        window = SDL_RenderGetWindow(static_cast<SDL_Renderer *>(lv_sdl_window_get_renderer(display)));
        if (!window || !lv_sdl_mouse_create()) throw std::runtime_error("Cannot initialize SDL input");
        screen = lv_screen_active();
        lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(screen,rgb565(0x0842),0);
        SDL_SetEventFilter(filter,this);
        SDL_StartTextInput();
    }
    ~Display() override {
        audio.close();
        SDL_StopTextInput();
        SDL_SetEventFilter(nullptr,nullptr);
        lv_deinit();
        SDL_Quit();
    }
    bool complete() const { return step == actionCount(); }
};

// Drive the real SDL input path and read back the LVGL labels.
void Display::testInput() {
    if (step >= actionCount()) throw std::runtime_error("Close did not end app.run");
    pump(80);
    auto actions = alarm ? alarmActions : calculatorActions;
    std::string action = actions[step].input;
    const char *expected = actions[step].before;
    bool found = false, armed = false;
    lv_obj_t *target = nullptr;
    for (unsigned i=0; i<lv_obj_get_child_count(screen); ++i) {
        auto obj = lv_obj_get_child(screen,i);
        if (lv_obj_check_type(obj,&lv_label_class)) {
            std::string value = lv_label_get_text(obj);
            if (expected && value==expected) found = true;
            if (value=="ALARM ARMED (+10 SECONDS)") armed = true;
        }
        if (lv_obj_check_type(obj,&lv_button_class) &&
            action==lv_label_get_text(lv_obj_get_child(obj,0))) target = obj;
    }
    if (alarm && step==1) {
        // Let the normal guest tick callback drive the countdown.
        auto elapsed = SDL_GetTicks()-armedAt;
        if (!found && armed && elapsed < 13000) return;
        if (elapsed < 8900 || elapsed > 13000 || audio.count() < armedBeeps+4)
            throw std::runtime_error("Alarm timing or SDL audio queue mismatch");
    }
    if (expected && !found)
        throw std::runtime_error(std::string("Expected result ")+expected);
    auto push = [](SDL_Event &e) {
        if (SDL_PushEvent(&e)<0) throw std::runtime_error(SDL_GetError());
    };
    if (actions[step].keyboard) {
        SDL_Event e{};
        e.type = SDL_TEXTINPUT;
        e.text.text[0] = action[0];
        push(e);
    } else {
        if (!target) throw std::runtime_error("Missing button "+action);
        for (auto type : {SDL_MOUSEBUTTONDOWN,SDL_MOUSEBUTTONUP}) {
            SDL_Event e{};
            e.type = type;
            e.button.windowID = SDL_GetWindowID(window);
            e.button.button = SDL_BUTTON_LEFT;
            e.button.x = lv_obj_get_x(target)+lv_obj_get_width(target)/2;
            e.button.y = lv_obj_get_y(target)+lv_obj_get_height(target)/2;
            push(e);
            pump(90);
        }
    }
    if (alarm && step==0) {
        armedAt = SDL_GetTicks();
        armedBeeps = audio.count()+1; // The next click callback queues the arm beep.
    }
    ++step;
}
}

int main(int argc, char **argv) try {
    const bool alarm = argc==3 && std::string(argv[2])=="--alarm-test";
    const bool test = alarm || (argc==3 && std::string(argv[2])=="--self-test");
    if (argc!=2 && !test) throw std::runtime_error("Usage: maia-vm file.mobj [--self-test|--alarm-test]");
    auto image = loadModule(argv[1]);
    Display display(test,alarm);
    int result = desktop::run(image,display);
    if (test) {
        if (!display.complete()) throw std::runtime_error("Unexpected early exit");
        if (alarm) std::cout << "PASS: 10 second alarm, SDL audio queue, reset and close\n";
        else std::cout << "PASS: SDL clicks 2+3*4 = 14, keyboard 2^3 = 8, clear and close\n";
    }
    return result;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
