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
static int32_t record_clip(const char *path, uint32_t s, uint32_t fps) {
    assert(!strcmp(path,"/sd/DCIM/VID013.AVI") && s==5 && fps==0);
    ++movies;
    return movies == 1 ? -10 : 5;
}
static int32_t preview(uint32_t s) { assert(s == 5); ++previews; return -7; }
static int32_t play(const char *path, uint32_t fps) {
    ++plays;
    assert(!fps && !strcmp(path,plays == 1 ? "/sd/DCIM/VID012.AVI" : "/sd/DCIM/VID013.AVI"));
    return 4;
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
int main(void) {
    maia_host_api_v1 host = {.alloc=allocate, .dealloc=free, .list_dir=list,
        .camera_snap=snap, .camera_view=preview, .video_record=record_clip, .video_play=play};
    const maia_module_context_t ctx = {.host=&host};
    gui_init(&ctx);
    assert(action(&host, PLAY)<0 && !plays);
    scan(&host);
    assert(action(&host, VIEW)==-7 && previews==1);
    assert(action(&host, PHOTO)==0 && photos==2);
    assert(action(&host, RECORD)<0 && movies==1);
    assert(action(&host, PLAY)==4 && plays==1);
    assert(action(&host, RECORD)==5 && movies==2);
    assert(action(&host, PLAY)==4 && plays==2);
    return 0;
}
