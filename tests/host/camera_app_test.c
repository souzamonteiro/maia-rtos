#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "../../examples/modules/camera/camera.c"

static int photos, movies, plays, previews;
static int32_t snap(const char *path) {
    ++photos;
    if (photos == 1) {
        assert(!strcmp(path, "/sd/DCIM/IMG004.JPG"));
        return -17;
    }
    assert(!strcmp(path,"/sd/DCIM/IMG005.JPG"));
    return 0;
}
static int32_t stream(const char *path, uint32_t playback, uint32_t limit_ms) {
    assert(limit_ms == 0);
    if (!path) { assert(!playback); ++previews; return -7; }
    if (playback) {
        ++plays;
        assert(!strcmp(path,plays == 1 ? "/sd/DCIM/VID012.AVI" : "/sd/DCIM/VID015.AVI"));
        return 4;
    }
    ++movies;
    if (movies < 3) assert(!strcmp(path,"/sd/DCIM/VID013.AVI"));
    if (movies == 3) assert(!strcmp(path,"/sd/DCIM/VID014.AVI"));
    if (movies == 4) assert(!strcmp(path,"/sd/DCIM/VID015.AVI"));
    return movies == 1 ? -10 : movies == 2 ? 0 : movies == 3 ? -17 : 81;
}
static int32_t list(const char *path, maia_dir_entry_t *e, uint32_t n) {
    assert(!strcmp(path,"/sd/DCIM") && n>=4);
    memset(e,0,n*sizeof(*e));
    strcpy(e[0].name,"img003.jpg");
    strcpy(e[1].name,"vid012.avi");
    strcpy(e[2].name,"VIDXYZ.AVI");
    strcpy(e[3].name,"VID999.AVI");
    e[3].is_dir = 1;
    return 4;
}
static void *allocate(uint32_t n, uint32_t flags) { (void)flags; return malloc(n); }
/* A held stop tap must not start another action when controls return. */
static int polls;
static int32_t touch(int32_t *x, int32_t *y, int32_t *pressed) {
    *x = LEFT + STEP * RECORD + 8;
    *y = BUTTON_Y + 8;
    *pressed = polls == 1 || polls == 2;
    return 0;
}
static int32_t next_poll(uint32_t delay) {
    assert(delay == 20);
    return ++polls == 4 ? -1 : 0;
}

int main(void) {
    maia_host_api_v1 host = {.alloc=allocate, .dealloc=free, .list_dir=list,
        .camera_snap=snap, .camera_stream=stream};
    const maia_module_context_t ctx = {.host=&host};
    gui_init(&ctx);
    assert(action(&host, PLAY)<0 && !plays);
    assert(action(&host, VIEW)<0 && !previews);
    host.struct_size = sizeof(host);
    scan(&host);
    assert(action(&host, VIEW)==-7 && previews==1);
    assert(action(&host, PHOTO)==0 && photos==2);
    assert(action(&host, RECORD)<0 && movies==1);
    assert(action(&host, PLAY)==4 && plays==1);
    assert(action(&host, RECORD)==81 && movies==4);
    assert(action(&host, PLAY)==4 && plays==2);
    const maia_input_api_t input = {.get_touch = touch};
    host.input = &input;
    host.sleep_ms = next_poll;
    movies = 0;
    assert(maia_module_main(&ctx) == 0 && movies == 1 && polls == 4);
    return 0;
}
