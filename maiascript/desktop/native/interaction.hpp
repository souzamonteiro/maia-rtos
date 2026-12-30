#pragma once
#include <SDL.h>
#include <lvgl.h>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace desktop {
struct Action {
    const char *input;
    const char *before = nullptr;
    bool keyboard = false;
    int x = 0, y = 0;
    int meter = -1, lines = -1;
};

class InteractionTest {
    bool alarm, gallery;
    uint32_t armedAt = 0;
    unsigned armedBeeps = 0;
    unsigned step = 0;
    unsigned clearedCount = 0;
    static constexpr Action calculatorActions[] = {
        {"2","= 0"}, {"+"}, {"3"}, {"*"}, {"4"}, {"COMPUTE (=)"}, {"CLEAR","= 14"},
        {"2","= 0",true}, {"^",nullptr,true}, {"3",nullptr,true}, {"=",nullptr,true},
        {"CLEAR","= 8"}, {"X","= 0"}
    };

    static constexpr Action alarmActions[] = {
        {"+10 SEC","TIMER: 00:00"}, {" ","ALARM FIRED! TAP RESET",true},
        {"X","ALARM DISARMED AND RESET"}
    };
    static constexpr Action galleryActions[] = {
        {"down","Window  /  ready",false,186,258,168,15},
        {"move","Slider  /  change",false,390,258,0,15},
        {"move",nullptr,false,800,400,140,15},
        {"up",nullptr,false,800,400,280,15},
        {"down",nullptr,false,225,300,280,15},
        {"up","CheckBox  /  toggle",false,225,300,280,1},
        {"down",nullptr,false,441,300},
        {"up","Switch  /  toggle",false,441,300},
        {"down",nullptr,false,700,436},
        {"up","2",false,700,436},
        {"A",nullptr,true}, {"Return","A",true},
        {"Notify","TextArea  /  submit"}, {"Reset","Hello from MaiaScript"},
        {"X","Reset the gallery?"}, {"Reset","Dialog  /  cancel"},
        {"No","Reset the gallery?"}, {"Reset","Dialog  /  cancel"},
        {"Yes","Reset the gallery?"}, {"Level -","Dialog  /  reset",false,0,0,168,15},
        {"Clear","Slider  /  change",false,0,0,140,15},
        {"Grid"}, {"Grid","CheckBox  /  toggle",false,0,0,140,1},
        {"Clear",nullptr,false,0,0,140,15},
        {"Grid"}, {"Grid","CheckBox  /  toggle",false,0,0,140,1},
        {"Clear",nullptr,false,0,0,140,15},
        {"X",nullptr,false,0,0,140,15}
    };
    size_t actionCount() const {
        if (gallery) return std::size(galleryActions);
        return alarm ? std::size(alarmActions) : std::size(calculatorActions);
    }

public:
    explicit InteractionTest(const std::string &option)
        : alarm(option=="--alarm-test"), gallery(option=="--gallery-test") {
        if (!alarm && !gallery && option!="--self-test")
            throw std::runtime_error("Unknown test option "+option);
    }

    void advance(lv_obj_t *layer, SDL_Window *window, unsigned beeps, void (*pump)(unsigned));
    void verify() const {
        if (step!=actionCount()) throw std::runtime_error("Unexpected early exit");
        if (gallery) std::cout << "PASS: slider, chart, toggles, list, text, notification, dialogs and close\n";
        else if (alarm) std::cout << "PASS: 10 second alarm, SDL audio queue, reset and close\n";
        else std::cout << "PASS: SDL clicks 2+3*4 = 14, keyboard 2^3 = 8, clear and close\n";
    }
};

// Drive the real SDL input path and read back the LVGL labels.
inline void InteractionTest::advance(lv_obj_t *layer, SDL_Window *window, unsigned beeps,
                                     void (*pump)(unsigned)) {
    if (step >= actionCount()) throw std::runtime_error("Close did not end app.run");
    pump(80);
    auto actions = gallery ? galleryActions : alarm ? alarmActions : calculatorActions;
    std::string action = actions[step].input;
    const char *expected = actions[step].before;
    bool found = false, armed = false;
    lv_obj_t *target = nullptr;
    int lines = 0, meter = 0;
    for (unsigned i=0; i<lv_obj_get_child_count(layer); ++i) {
        auto obj = lv_obj_get_child(layer,i);
        if (lv_obj_check_type(obj,&lv_line_class)) ++lines;
        if (lv_obj_get_x(obj)==312 && lv_obj_get_y(obj)==364 &&
            lv_color_to_u16(lv_obj_get_style_bg_color(obj,0))==0x36d5)
            meter = lv_obj_get_width(obj);
        if (lv_obj_check_type(obj,&lv_label_class)) {
            std::string value = lv_label_get_text(obj);
            if (expected && value==expected) found = true;
            if (value=="ALARM ARMED (+10 SECONDS)") armed = true;
        }
        if (lv_obj_check_type(obj,&lv_button_class) &&
            action==lv_label_get_text(lv_obj_get_child(obj,0))) target = obj;
    }
    if ((actions[step].lines>=0 && actions[step].lines!=lines) ||
        (actions[step].meter>=0 && actions[step].meter!=meter))
        throw std::runtime_error("Unexpected chart at step "+std::to_string(step)+
            ": lines="+std::to_string(lines)+", meter="+std::to_string(meter));
    if (gallery && step && std::string(actions[step-1].input)=="Clear") {
        unsigned count = lv_obj_get_child_count(layer);
        if (clearedCount && count!=clearedCount)
            throw std::runtime_error("Gallery repaint left stale LVGL objects");
        clearedCount = count;
    }
    if (alarm && step==1) {
        // Let the normal guest tick callback drive the countdown.
        auto elapsed = SDL_GetTicks()-armedAt;
        if (!found && armed && elapsed < 13000) return;
        if (elapsed < 8900 || elapsed > 13000 || beeps < armedBeeps+4)
            throw std::runtime_error("Alarm timing or SDL audio queue mismatch");
    }
    if (expected && !found)
        throw std::runtime_error(std::string("Expected result ")+expected);
    auto push = [](SDL_Event &e) {
        if (SDL_PushEvent(&e)<0) throw std::runtime_error(SDL_GetError());
    };
    auto mouse = [&](Uint32 type, int x, int y) {
        SDL_Event e{};
        e.type = type;
        if (type==SDL_MOUSEMOTION) {
            e.motion.windowID = SDL_GetWindowID(window);
            e.motion.state = SDL_BUTTON_LMASK;
            e.motion.x = x;
            e.motion.y = y;
        } else {
            e.button.windowID = SDL_GetWindowID(window);
            e.button.button = SDL_BUTTON_LEFT;
            e.button.x = x;
            e.button.y = y;
        }
        push(e);
    };
    auto press = [&](int x,int y) {
        for (auto type : {SDL_MOUSEBUTTONDOWN,SDL_MOUSEBUTTONUP}) {
            mouse(type,x,y);
            pump(90);
        }
    };
    // These must not queue guest events or advance the script. A leaked
    // background click would leave the modal open at the next assertion.
    if (gallery && action=="No") press(400,140);
    if (gallery && step==0) press(30,30);
    if (actions[step].x) {
        mouse(action=="move" ? SDL_MOUSEMOTION :
              action=="down" ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP,
              actions[step].x,actions[step].y);
    } else if (actions[step].keyboard) {
        SDL_Event e{};
        if (action=="Return") {
            e.type = SDL_KEYDOWN;
            e.key.keysym.sym = SDLK_RETURN;
        } else {
            e.type = SDL_TEXTINPUT;
            e.text.text[0] = action[0];
        }
        push(e);
    } else {
        if (!target) throw std::runtime_error("Missing button "+action);
        press(lv_obj_get_x(target)+lv_obj_get_width(target)/2,
              lv_obj_get_y(target)+lv_obj_get_height(target)/2);
    }
    if (alarm && step==0) {
        armedAt = SDL_GetTicks();
        armedBeeps = beeps+1; // The next click callback queues the arm beep.
    }
    ++step;
}
}
