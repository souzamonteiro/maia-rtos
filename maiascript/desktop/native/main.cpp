#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <lvgl.h>
#include "module.hpp"
#include "sd.hpp"
#include "audio.hpp"
#include "interaction.hpp"
#include "notes_test.hpp"
#include <algorithm>
#include <deque>
#include <iostream>
#include <optional>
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

class Console final : public desktop::Backend {
    bool pollTouch(desktop::Touch &) override { return false; }
    void draw(const std::string &, const int32_t *, int, int, const std::string &) override {
        throw std::runtime_error("Display or audio requested in console mode");
    }
    desktop::Event next(int) override {
        throw std::runtime_error("Event loop requested in console mode");
    }
};

class Display final : public desktop::Backend {
    lv_obj_t *screen;
    SDL_Window *window;
    lv_obj_t *dialog = nullptr;
    lv_area_t bounds{};
    bool hasWindow = false;
    lv_point_t dialogOrigin{}, lastPoint{};
    bool dragging = false;
    bool unsaved = false;

    void dirty(bool changed) override { unsaved = changed; }

    bool canClose() {
        if (!unsaved) return true;
        if (test) throw std::runtime_error("Test tried to discard unsaved notes");
        const SDL_MessageBoxButtonData buttons[] = {
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,
             0, "Keep editing"},
            {0, 1, "Discard"}
        };
        SDL_MessageBoxData question{SDL_MESSAGEBOX_WARNING,window,"Maia Notes",
            "Discard unsaved changes?",2,buttons,nullptr};
        int choice = 0;
        return SDL_ShowMessageBox(&question,&choice)==0 && choice==1;
    }

    lv_obj_t *layer() const { return dialog ? dialog : screen; }
    std::mutex lock;
    std::deque<desktop::Event> pending;
    std::optional<lv_point_t> release;
    desktop::Touch contact;

    bool pollTouch(desktop::Touch &sample) override {
        // Run on the main thread. The filter only records state and queues
        // events, so polling never calls into the guest or consumes input.
        SDL_PumpEvents();
        std::lock_guard<std::mutex> guard(lock);
        sample = contact;
        return true;
    }
    uint32_t lastTick = 0;
    Audio audio;
    desktop::InteractionTest *test;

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
        // Keep real mouse motion out of scripted drags in visible windows.
        if (ui.test && event->type==SDL_MOUSEMOTION &&
            event->motion.which!=desktop::InteractionTest::mouseId) return 0;
        if (event->type==SDL_MOUSEMOTION && (event->motion.state & SDL_BUTTON_LMASK)) {
            std::lock_guard<std::mutex> guard(ui.lock);
            ui.contact = {event->motion.x, event->motion.y, true};
        }
        if (event->type==SDL_WINDOWEVENT && event->window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
            std::lock_guard<std::mutex> guard(ui.lock);
            ui.contact.pressed = false;
        }
        if (event->type==SDL_MOUSEBUTTONDOWN || event->type==SDL_MOUSEBUTTONUP) {
            auto &button = event->button;
            if (ui.test && button.which!=desktop::InteractionTest::mouseId) return 0;
            if (button.button==SDL_BUTTON_LEFT) {
                std::lock_guard<std::mutex> guard(ui.lock);
                if (event->type == SDL_MOUSEBUTTONDOWN) ui.contact = {button.x, button.y, true};
                else ui.contact.pressed = false;
                ui.release.reset();
                // LVGL's SDL mouse driver retains the previous motion position
                // on button up. This display uses unscaled SDL coordinates.
                if (event->type==SDL_MOUSEBUTTONUP)
                    ui.release = lv_point_t{button.x,button.y};
            }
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
            if (key == SDLK_LEFT || key == SDLK_RIGHT)
                ui.enqueue({"key",0,key==SDLK_LEFT ? 130 : 131});
            if (key == SDLK_ESCAPE) ui.enqueue({"escape"});
            if (key == SDLK_KP_ENTER) key = SDLK_RETURN;
            if (key == SDLK_RETURN || key == SDLK_DELETE || key == SDLK_BACKSPACE)
                ui.enqueue({"key",0,key});
            return 0;
        }
        return 1;
    }

    // The screen owns a gesture through release. Buttons have their own
    // LVGL target and never start a second gesture on the guest canvas.
    static void pointer(lv_event_t *event) {
        auto &ui = *static_cast<Display *>(lv_event_get_user_data(event));
        auto code = lv_event_get_code(event);
        lv_point_t point;
        lv_indev_get_point(lv_event_get_indev(event),&point);
        if (code==LV_EVENT_PRESSED) {
            if (ui.dialog || point.x<ui.bounds.x1 || point.x>ui.bounds.x2 ||
                point.y<ui.bounds.y1 || point.y>ui.bounds.y2) return;
            ui.dragging = true;
            ui.enqueue({"down",0,point.x,point.y});
        } else if (ui.dragging) {
            if (code==LV_EVENT_RELEASED || code==LV_EVENT_PRESS_LOST) {
                ui.dragging = false;
                std::lock_guard<std::mutex> guard(ui.lock);
                if (ui.release) point = *ui.release;
                ui.release.reset();
                ui.pending.push_back({"up",0,point.x,point.y});
            } else if (point.x!=ui.lastPoint.x || point.y!=ui.lastPoint.y) {
                ui.enqueue({"move",0,point.x,point.y});
            }
        }
        ui.lastPoint = point;
    }

    static void click(lv_event_t *event) {
        auto &ui = *static_cast<Display *>(lv_event_get_user_data(event));
        auto button = lv_event_get_target_obj(event);
        if (lv_obj_has_flag(button,LV_OBJ_FLAG_USER_1)) ui.enqueue({"escape"});
        else ui.enqueue({"click",0,lv_obj_get_x(button),lv_obj_get_y(button)});
    }

    void button(int x,int y,int w,int h,const std::string &title,int bg,int fg,bool close=false) {
        auto obj = lv_button_create(layer());
        place(obj,x,y,w,h);
        lv_obj_set_style_bg_color(obj,rgb565(bg),0);
        lv_obj_set_style_bg_opa(obj,LV_OPA_COVER,0);
        lv_obj_set_style_bg_color(obj,rgb565(0x046e),LV_STATE_PRESSED);
        lv_obj_set_style_radius(obj,5,0);
        lv_obj_center(label(obj,title,fg));
        if (close) lv_obj_add_flag(obj,LV_OBJ_FLAG_USER_1);
        lv_obj_add_event_cb(obj,click,LV_EVENT_CLICKED,this);
    }

    void line(const int32_t *a) {
        int x = std::min(a[0],a[2]), y = std::min(a[1],a[3]);
        auto obj = lv_line_create(layer());
        place(obj,x,y,std::max(a[0],a[2])-x+1,std::max(a[1],a[3])-y+1);
        // LVGL retains the point array until the line is deleted.
        auto points = new lv_point_precise_t[2];
        for (int i=0; i<2; ++i) {
            points[i].x = a[2*i]-x;
            points[i].y = a[2*i+1]-y;
        }
        lv_obj_add_event_cb(obj,[](lv_event_t *e) {
            delete[] static_cast<lv_point_precise_t *>(lv_event_get_user_data(e));
        },LV_EVENT_DELETE,points);
        lv_line_set_points(obj,points,2);
        // Overlap thick stroke endpoints so adjacent arc segments join.
        lv_obj_set_style_line_width(obj,std::clamp(int(a[5]),1,32),0);
        lv_obj_set_style_line_rounded(obj,a[5]>2,0);
        lv_obj_set_style_line_color(obj,rgb565(a[4]),0);
    }

    void removePrevious(const lv_obj_class_t *type,int x,int y,int w=0,int h=0) {
        auto parent = layer();
        lv_obj_update_layout(parent);
        for (int i=int(lv_obj_get_child_count(parent))-1; i>=0; --i) {
            auto child = lv_obj_get_child(parent,i);
            if (lv_obj_get_x(child)!=x || lv_obj_get_y(child)!=y) continue;
            if (type==&lv_obj_class && (lv_obj_get_style_border_width(child,0)==0 ||
                lv_obj_get_width(child)!=w || lv_obj_get_height(child)!=h)) continue;
            if (lv_obj_check_type(child,type)) {
                lv_obj_delete(child);
                return;
            }
        }
    }

    void box(int x,int y,int w,int h,int color,bool fill) {
        auto parent = layer();
        if (fill) {
            // A repaint replaces the previous objects inside the dirty area.
            lv_obj_update_layout(parent);
            for (int i=int(lv_obj_get_child_count(parent))-1; i>=0; --i) {
                auto child = lv_obj_get_child(parent,i);
                lv_area_t area;
                lv_obj_get_coords(child,&area);
                // A long text run can extend beyond its original panel.
                bool text = lv_obj_check_type(child,&lv_label_class);
                if (area.x1>=x && area.y1>=y && area.x1<x+w && area.y1<y+h &&
                    (text || (area.x2<x+w && area.y2<y+h)))
                    lv_obj_delete(child);
            }
        }
        if (!fill) removePrevious(&lv_obj_class,x,y,w,h);
        auto obj = lv_obj_create(parent);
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
            if (!hasWindow) {
                hasWindow = true;
                bounds = {a[0],a[1],a[0]+a[2]-1,a[1]+a[3]-1};
                SDL_SetWindowTitle(window,title.c_str());
            } else {
                if (dialog) throw std::runtime_error("Nested dialogs are unsupported");
                dialog = lv_obj_create(screen);
                place(dialog,0,0,1280,720);
                lv_obj_add_flag(dialog,LV_OBJ_FLAG_CLICKABLE);
                dialogOrigin = {a[0],a[1]};
            }
            box(a[0],a[1],a[2],a[3],0x10c4,true);
            box(a[0],a[1],a[2],a[3],a[5],false);
            lv_obj_set_pos(label(layer(),title,a[5]),a[0]+16,a[1]+14);
            button(a[0]+a[2]-50,a[1]+8,40,32,"X",0x9926,0xffff,true);
        } else if (op=="draw_button") {
            button(a[0],a[1],a[2],a[3],title,a[5],a[6]);
        } else if (op=="draw_text") {
            removePrevious(&lv_label_class,a[0],a[1]);
            lv_obj_set_pos(label(layer(),title,a[3]),a[0],a[1]);
        } else if (op=="draw_line") {
            line(a);
        } else if (op=="fill_rect" || op=="draw_rect") {
            // The guest closes a dialog by repainting the panel under its origin.
            if (dialog && op=="fill_rect" && a[0]<=dialogOrigin.x && a[1]<=dialogOrigin.y &&
                a[0]+a[2]>dialogOrigin.x && a[1]+a[3]>dialogOrigin.y) {
                lv_obj_delete(dialog);
                dialog = nullptr;
            }
            box(a[0],a[1],a[2],a[3],a[4],op=="fill_rect");
        } else if (op=="play_beep") {
            audio.beep(a[0],a[1]);
        } else {
            throw std::runtime_error("Unsupported LVGL operation " + op);
        }
    }

    static void pump(unsigned ms) {
        auto start = SDL_GetTicks();
        do {
            lv_timer_handler();
            SDL_Delay(5);
        } while (SDL_GetTicks()-start < ms);
    }

    desktop::Event next(int interval) override {
        if (test) test->advance(layer(),window,audio.count(),pump);
        auto start = SDL_GetTicks();
        for (;;) {
            pump(5);
            auto now = SDL_GetTicks();
            std::unique_lock<std::mutex> guard(lock);
            if (!pending.empty()) {
                auto event = pending.front();
                pending.pop_front();
                guard.unlock();
                if (event.op=="escape") {
                    if (dialog) return {"key",now,27};
                    event.op = "quit";
                }
                if (event.op=="quit" && !canClose()) continue;
                event.time = now;
                return event;
            }
            if (interval && now-lastTick >= unsigned(interval)) {
                lastTick = now;
                return {"tick",now};
            }
            if (test && now-start > 2000) throw std::runtime_error("SDL input timed out");
        }
    }

public:
    explicit Display(desktop::InteractionTest *script) : test(script) {
        SDL_SetMainReady();
        if (test) SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if (SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
        lv_init();
        auto display = lv_sdl_window_create(1280,720);
        if (!display) throw std::runtime_error("Cannot create LVGL display");
        lv_sdl_window_set_resizeable(display,false);
        window = SDL_RenderGetWindow(static_cast<SDL_Renderer *>(lv_sdl_window_get_renderer(display)));
        if (!window || !lv_sdl_mouse_create()) throw std::runtime_error("Cannot initialize SDL input");
        screen = lv_screen_active();
        lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(screen,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(screen,LV_OBJ_FLAG_PRESS_LOCK);
        for (auto code : {LV_EVENT_PRESSED,LV_EVENT_PRESSING,LV_EVENT_RELEASED,LV_EVENT_PRESS_LOST})
            lv_obj_add_event_cb(screen,pointer,code,this);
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
};
}

static int runApp(const desktop::Image &image, const char *option, const char *notesPath,
                  const desktop::SdRoot *sd, const desktop::SdRoot *kv = nullptr) {
    std::optional<desktop::InteractionTest> test;
    if (option) test.emplace(option);
    Display display(test ? &*test : nullptr);
    int result = desktop::run(image,display,notesPath,false,sd,kv);
    if (test) test->verify();
    return result;
}

int main(int argc, char **argv) try {
    const char *usage = "Usage: maia-vm file.mobj [--notes | [--console] [--sd DIR | --sd-ro DIR]] "
                        "[--kv DIR | --kv-ro DIR] or file.mobj --<app>-test";
    if (argc < 2) throw std::runtime_error(usage);
    auto image = loadModule(argv[1]);
    if (argc == 3 && std::string(argv[2]) == "--notes-test")
        return desktop::testNotes(image,[](const auto &app, auto option, auto path, auto sd) {
            return runApp(app,option,path,sd);
        });
    std::optional<desktop::SdRoot> sd, kv;
    bool notes = false, console = false;
    for (int i=2; i<argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--console" && !console && !notes) console = true;
        else if (arg == "--notes" && !notes && !sd && !console) notes = true;
        else if ((arg == "--sd" || arg == "--sd-ro") && !sd && !notes && i+1 < argc)
            sd.emplace(argv[++i],arg == "--sd-ro");
        else if ((arg == "--kv" || arg == "--kv-ro") && !kv && i+1 < argc)
            kv.emplace(argv[++i],arg == "--kv-ro");
        else if (argc == 3 && arg.size() >= 5 && arg.substr(arg.size()-5) == "-test")
            return runApp(image,argv[i],nullptr,nullptr);
        else throw std::runtime_error(usage);
    }
    if (kv && sd) {
        for (auto p = kv->path(); ; p = p.parent_path()) {
            if (std::filesystem::equivalent(p,sd->path()))
                throw std::runtime_error("Keep the KV directory outside /sd");
            if (p == p.root_path()) break;
        }
    }
    if (console) {
        Console terminal;
        return desktop::run(image,terminal,nullptr,false,sd ? &*sd : nullptr,kv ? &*kv : nullptr);
    }
    if (sd) std::cout << "/sd " << (sd->isReadOnly() ? "(read only) " : "(read/write) ")
                      << sd->path() << std::endl;
    if (kv) std::cout << "Settings " << (kv->isReadOnly() ? "(read only) " : "(read/write) ")
                      << kv->path() / "maia.kv" << std::endl;
    if (notes) {
        SDL_SetMainReady();
        char *dir = SDL_GetPrefPath("MaiaRTOS","MaiaScript VM");
        if (!dir) throw std::runtime_error(SDL_GetError());
        std::string path = std::string(dir)+"notes.txt";
        SDL_free(dir);
        std::cout << "Local Notes file: " << path << std::endl;
        return runApp(image,nullptr,path.c_str(),nullptr,kv ? &*kv : nullptr);
    }
    return runApp(image,nullptr,nullptr,sd ? &*sd : nullptr,kv ? &*kv : nullptr);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
