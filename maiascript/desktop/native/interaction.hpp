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
    const Action *actions = nullptr;
    size_t count = 0;
    std::string name;
    int previousSpoke = -1;
    unsigned spokeObjects = 0;
    template<size_t N> void select(const Action (&script)[N]) {
        actions = script;
        count = N;
    }
    uint32_t armedAt = 0;
    unsigned armedBeeps = 0;
    unsigned step = 0;
    unsigned clearedCount = 0;
    static constexpr Action calculatorActions[] = {
        {"2","= 0"}, {"+"}, {"3"}, {"*"}, {"4"}, {"COMPUTE (=)"}, {"CLEAR","= 14"},
        {"2","= 0",true}, {"^",nullptr,true}, {"3",nullptr,true}, {"=",nullptr,true},
        {"CLEAR","= 8"}, {"X","= 0"}
    };

    static constexpr Action touchActions[] = {
        {"down",nullptr,false,180,220}, {"tick"},
        {"move",nullptr,false,280,290}, {"up",nullptr,false,305,315}, {"tick"}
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
    static constexpr Action selectorActions[] = {
        {"down","Ocean",false,210,230}, {"up","Orchid",false,210,230},
        {"down",nullptr,false,1060,230}, {"up","0",false,1060,230},
        {"down",nullptr,false,210,230}, {"up",nullptr,false,210,230},
        {"down",nullptr,false,200,310}, {"up","Amber",false,200,310},
        {"down",nullptr,false,820,230}, {"up","-1",false,820,230},
        {"down",nullptr,false,520,320}, {"up",nullptr,false,520,320},
        {"down","February",false,530,530}, {"move",nullptr,false,530,220},
        {"up","December",false,530,220}, {"down",nullptr,false,530,418},
        {"up",nullptr,false,530,418}, {"X","July"}
    };
    static constexpr Action meterActions[] = {
        {"down","65%",false,356,330}, {"up","65%",false,356,330},
        {"down",nullptr,false,278,408}, {"move","0%",false,356,220},
        {"move","50%",false,434,408}, {"up","100%",false,434,408},
        {"down",nullptr,false,995,330}, {"up","Tap to resume",false,995,330},
        {"tick","Tap to resume"}, {"down","Tap to resume",false,995,330},
        {"up","Tap to pause",false,995,330}, {"tick","Tap to pause"},
        {"tick","Tap to pause"}, {"X","100%"}
    };
    static constexpr Action keyActions[] = {
        {"down","|",false,920,320}, {"up",nullptr,false,1010,320},
        {"down","|",false,920,320}, {"move",nullptr,false,1010,320},
        {"up",nullptr,false,920,320}, {"down","|",false,920,320},
        {"up",nullptr,false,920,320}, {"Left","7|",true},
        {"down","|7",false,170,500}, {"up",nullptr,false,170,500},
        {"down","Q",false,150,366}, {"up",nullptr,false,150,366},
        {"Right","Q|7",true}, {"Return","Q7|",true}, {"X","Q7"}
    };
    static constexpr Action editActions[] = {
        {"Keys","ac|"}, {"down",nullptr,false,550,558}, {"up",nullptr,false,550,558},
        {"down","a|c",false,595,511}, {"up",nullptr,false,595,511},
        {"Backspace","ab|c",true}, {"b","a|c",true}, {"Right","ab|c",true},
        {"Return","abc|",true}, {"Keys","abc\n|"}, {"Save","abc\n|"},
        {"X","Saved /sd/notes.txt"}
    };
    static constexpr Action failedSaveActions[] = {
        {"x","ac|",true}, {"Save","acx|"}, {"Backspace","Save failed",true}, {"X","ac|"}
    };
    static constexpr Action reopenActions[] = {{"X","abc\n|"}};

public:
    static constexpr Uint32 mouseId = 0x4d414941;
    explicit InteractionTest(const std::string &option) : name(option) {
        if (option=="--self-test") select(calculatorActions);
        else if (option=="--touch-test") select(touchActions);
        else if (option=="--alarm-test") select(alarmActions);
        else if (option=="--gallery-test") select(galleryActions);
        else if (option=="--selectors-test") select(selectorActions);
        else if (option=="--meters-test") select(meterActions);
        else if (option=="--keys-test") select(keyActions);
        else if (option=="--edit-test") select(editActions);
        else if (option=="--failed-save-test") select(failedSaveActions);
        else if (option=="--reopen-test") select(reopenActions);
        else throw std::runtime_error("Unknown test option "+option);
    }

    void advance(lv_obj_t *layer, SDL_Window *window, unsigned beeps, void (*pump)(unsigned));
    void verify() const {
        if (step!=count) throw std::runtime_error("Unexpected early exit");
        if (actions==galleryActions) std::cout << "PASS: slider, chart, toggles, list, text, notification, dialogs and close\n";
        else if (actions==alarmActions) std::cout << "PASS: 10 second alarm, SDL audio queue, reset and close\n";
        else if (actions==selectorActions) std::cout << "PASS: dropdown, roller, spin box and list drag\n";
        else if (actions==meterActions) std::cout << "PASS: arc, paused and running spinner\n";
        else if (actions==keyActions) std::cout << "PASS: canceled press, matrix, shift and submission\n";
        else if (actions==calculatorActions) std::cout << "PASS: SDL clicks 2+3*4 = 14, keyboard 2^3 = 8, clear and close\n";
    }
};

// Drive the real SDL input path and read back the LVGL labels.
inline void InteractionTest::advance(lv_obj_t *layer, SDL_Window *window, unsigned beeps,
                                     void (*pump)(unsigned)) {
    if (step >= count) throw std::runtime_error("Close did not end app.run");
    pump(80);
    bool gallery = actions==galleryActions, alarm = actions==alarmActions;
    int spoke = -1, spokes = 0;
    std::string action = actions[step].input;
    const char *expected = actions[step].before;
    bool found = false, armed = false;
    lv_obj_t *target = nullptr;
    int lines = 0, meter = 0;
    for (unsigned i=0; i<lv_obj_get_child_count(layer); ++i) {
        auto obj = lv_obj_get_child(layer,i);
        if (lv_obj_check_type(obj,&lv_line_class)) {
            ++lines;
            if (lv_obj_get_style_line_width(obj,0)==7 && ++spokes==1)
                spoke = lv_obj_get_x(obj)*1000+lv_obj_get_y(obj);
        }
        if (lv_obj_get_x(obj)==312 && lv_obj_get_y(obj)==364 &&
            lv_color_to_u16(lv_obj_get_style_bg_color(obj,0))==0x36d5)
            meter = lv_obj_get_width(obj);
        if (lv_obj_check_type(obj,&lv_label_class)) {
            std::string value = lv_label_get_text(obj);
            if (expected && value==expected) {
                if (actions!=selectorActions) found = true;
                else if (action=="X") found |= lv_obj_get_x(obj)==826 && lv_obj_get_y(obj)==458;
                else if (value=="February") found |= lv_obj_get_x(obj)==826 && lv_obj_get_y(obj)==418;
                else found = true;
            }
            if (value=="ALARM ARMED (+10 SECONDS)") armed = true;
        }
        if (lv_obj_check_type(obj,&lv_button_class) &&
            action==lv_label_get_text(lv_obj_get_child(obj,0))) target = obj;
    }
    if ((actions[step].lines>=0 && actions[step].lines!=lines) ||
        (actions[step].meter>=0 && actions[step].meter!=meter))
        throw std::runtime_error("Unexpected chart at step "+std::to_string(step)+
            ": lines="+std::to_string(lines)+", meter="+std::to_string(meter));
    if (actions==meterActions) {
        if (spokes!=16) throw std::runtime_error("Unexpected spinner spoke count");
        if (step && std::string(actions[step-1].input)=="tick") {
            bool paused = std::string(actions[step-1].before)=="Tap to resume";
            if ((spoke==previousSpoke)!=paused || lv_obj_get_child_count(layer)!=spokeObjects)
                throw std::runtime_error("Unexpected spinner movement or stale drawing");
        }
        previousSpoke = spoke;
        spokeObjects = lv_obj_get_child_count(layer);
    }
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
        throw std::runtime_error(name+" step "+std::to_string(step)+" expected "+expected);
    if (action=="tick") { ++step; return; }
    auto push = [](SDL_Event &e) {
        if (SDL_PushEvent(&e)<0) throw std::runtime_error(SDL_GetError());
    };
    auto mouse = [&](Uint32 type, int x, int y) {
        SDL_Event e{};
        e.type = type;
        if (type==SDL_MOUSEMOTION) {
            e.motion.which = mouseId;
            e.motion.windowID = SDL_GetWindowID(window);
            e.motion.state = SDL_BUTTON_LMASK;
            e.motion.x = x;
            e.motion.y = y;
        } else {
            e.button.which = mouseId;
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
        if (actions==meterActions || actions==touchActions) pump(90);
    } else if (actions[step].keyboard) {
        SDL_Event e{};
        if (action.size()>1) {
            e.type = SDL_KEYDOWN;
            e.key.keysym.sym = SDL_GetKeyFromName(action.c_str());
            if (e.key.keysym.sym==SDLK_UNKNOWN) throw std::runtime_error("Unknown key "+action);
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
