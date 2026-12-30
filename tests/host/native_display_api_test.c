#include <assert.h>
#include <stdint.h>
#include <string.h>

#include <maia/kernel.h>
#include <maia/services/lcd_output.h>
#include <maia/services/vfs.h>
#include <maia/services/native_display.h>

void maia_native_display_test_reset(void);

static uint16_t frame[720U * 1280U];
static uint32_t file_size, remaining;
static int file_open, short_read, opens, failures, retries, stat_busy, open_busy, close_busy;

maia_vfs_result_t maia_vfs_stat(const char *path, maia_vfs_info_t *info) {
    assert(strcmp(path, "/sd/wallpaper.raw") == 0);
    if (stat_busy) { --stat_busy; return MAIA_VFS_BUSY; }
    *info = (maia_vfs_info_t){file_size, 0};
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_open(const char *path, uint32_t flags, maia_vfs_fd_t *fd) {
    assert(!file_open && path && flags == MAIA_VFS_OPEN_READ);
    if (open_busy) { --open_busy; return MAIA_VFS_BUSY; }
    ++opens;
    file_open = 1;
    remaining = file_size;
    *fd = 9;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_read(maia_vfs_fd_t fd, void *buf, uint32_t n, uint32_t *got) {
    assert(file_open && fd == 9 && n <= remaining && n <= 32768);
    if (failures && remaining < file_size) {
        --failures;
        return MAIA_VFS_BUSY;
    }
    if (short_read && remaining < file_size) n = 0;
    memset(buf, 0x55, n);
    remaining -= n;
    *got = n;
    return MAIA_VFS_OK;
}
maia_vfs_result_t maia_vfs_close(maia_vfs_fd_t fd) {
    assert(file_open && fd == 9);
    if (close_busy) { --close_busy; return MAIA_VFS_BUSY; }
    file_open = 0;
    return MAIA_VFS_OK;
}

static unsigned lease_active,lease_begins,lease_publishes,exclusive_calls;
static int exclusive_value,begin_fails,publish_fails;
static char console_log[512];

maia_status_t maia_lcd_output_direct_begin(uint16_t **pixels){
    ++lease_begins;
    if(begin_fails)return MAIA_ERR_BUSY;
    assert(!lease_active);
    lease_active=1;*pixels=frame;return MAIA_OK;
}

static uint16_t back[720U * 1280U];
static unsigned swaps, replacements, pauses;
static int fail_replace;
void maia_task_delay_ticks(uint32_t ticks) {
    if (ticks == 1) {
        assert(!lease_active);
        ++retries;
        return;
    }
    assert(file_open && !lease_active && ticks == 2);
    ++pauses;
}
maia_status_t maia_lcd_output_replace_begin(uint16_t **pixels) {
    assert(!lease_active);
    assert(!file_open);
    if (fail_replace) return MAIA_ERR_BUSY;
    ++replacements;
    *pixels = back;
    lease_active = 2;
    return MAIA_OK;
}
maia_status_t maia_lcd_output_edit_publish(void) {
    assert(lease_active == 2);
    memcpy(frame, back, sizeof frame);
    lease_active = 0;
    ++swaps;
    return MAIA_OK;
}
static uint32_t box[4];
maia_status_t maia_lcd_output_direct_flush(uint32_t x0,uint32_t y0,uint32_t x1,uint32_t y1){
    assert(lease_active);
    box[0]=x0;box[1]=y0;box[2]=x1;box[3]=y1;
    return publish_fails?MAIA_ERR_BUSY:MAIA_OK;
}

maia_status_t maia_lcd_output_direct_end(void){
    ++lease_publishes;
    assert(lease_active);lease_active=0;return MAIA_OK;
}

void maia_display_set_exclusive(int value){
    ++exclusive_calls;exclusive_value=value;
}

void maia_console_puts(const char *text){
    size_t used=strlen(console_log),len=strlen(text);
    assert(used+len<sizeof console_log);
    memcpy(console_log+used,text,len+1U);
}

int main(void){
    const maia_display_api_t *api=maia_native_display_api();
    assert(api&&api->width==1280&&api->height==720);
    assert(api->put_pixel&&api->fill_rect&&api->sync&&api->acquire_exclusive&&api->release_exclusive);
    assert(api->get_framebuffer&&api->get_framebuffer()==0);
    maia_native_display_test_reset();
    memset(frame,0,sizeof frame);

    assert(maia_native_display_scope_begin()==0);
    assert(api->acquire_exclusive()==0&&exclusive_value==1);
    assert(maia_native_display_scope_begin()==0);
    assert(api->acquire_exclusive()==0&&api->acquire_exclusive()==0);
    assert(api->fill_rect(0,0,1,1,0xF800U)==0);
    assert(api->release_exclusive()==0);
    assert(maia_native_display_scope_end()==0&&exclusive_value==1);
    assert(api->release_exclusive()==0&&exclusive_value==0);
    assert(maia_native_display_scope_end()==0);
    const char *path = "/sd/wallpaper.raw";
    assert(maia_native_display_scope_begin() == 0);
    file_size = sizeof(frame);
    assert(maia_native_display_wallpaper(path) < 0 && !file_open);
    assert(api->acquire_exclusive() == 0);
    file_size--;
    assert(maia_native_display_wallpaper(path) < 0 && !lease_active);
    file_size++;
    short_read = 1;
    assert(maia_native_display_wallpaper(path) < 0 && !file_open);
    short_read = 0;
    assert(!retries);
    failures = 5001;
    assert(maia_native_display_wallpaper(path) < 0 && retries == 5000 && !file_open);
    assert(!lease_active && !swaps && !replacements);
    retries = 0;
    stat_busy = 3000;
    failures = 1;
    open_busy = close_busy = 1;
    assert(maia_native_display_wallpaper(path) == 0 && !remaining && !file_open);
    assert(pauses == 14 && replacements == 1 && opens == 3 && retries == 3003 && !swaps);
    assert(back[0] == 0x5555 && back[720 * 1280 - 1] == 0x5555);
    assert(frame[0] != 0x5555);
    assert(api->put_pixel(1279, 0, 0x1234) == 0);
    api->sync();
    assert(swaps == 1 && frame[0] == 0x1234 && frame[1] == 0x5555);
    assert(maia_native_display_scope_begin() == 0);
    assert(maia_native_display_scope_end() == 0);
    assert(maia_native_display_wallpaper(path) == 0 && opens == 3 && retries == 3003);
    api->sync();
    assert(pauses == 14 && swaps == 2 && frame[0] == 0x5555);
    assert(api->release_exclusive() == 0);
    assert(maia_native_display_scope_end() == 0);
    assert(api->acquire_exclusive() == 0);
    assert(maia_native_display_wallpaper(path) == 0 && opens == 4);
    assert(api->release_exclusive() == 0);
    /* A CLI child interrupts its caller inside read_key. No desktop
     * launcher runs on return to repaint the covered area. */
    assert(maia_native_display_scope_begin() == 0);
    assert(api->acquire_exclusive() == 0);
    for (size_t i = 0; i < sizeof frame / sizeof frame[0]; ++i)
        frame[i] = (uint16_t)(i * 37U);
    unsigned initial_swaps = swaps, initial_leases = lease_begins;
    maia_native_display_serial_command(1);
    assert(!maia_native_display_serial_child());
    assert(maia_native_display_scope_begin() == 0);
    assert(maia_native_display_serial_child());
    assert(maia_native_display_scope_end() == 0);
    assert(swaps == initial_swaps && lease_begins == initial_leases);
    assert(maia_native_display_scope_begin() == 0);
    assert(api->acquire_exclusive() == 0);
    assert(api->fill_rect(100, 50, 1080, 620, 0xffff) == 0);
    api->sync();
    assert(frame[720 * 640 + 100] == 0xffff);
    assert(maia_native_display_wallpaper(path) < 0);
    assert(maia_native_display_scope_begin() == 0);
    assert(!maia_native_display_serial_child());
    assert(api->put_pixel(1279, 0, 0x1234) == 0);
    assert(maia_native_display_scope_end() == 0 && swaps == initial_swaps);
    assert(api->put_pixel(0, 719, 0x5678) == 0);
    assert(maia_native_display_scope_end() == 0);
    assert(swaps == initial_swaps + 1 && exclusive_value == 1 && !lease_active);
    for (size_t i = 0; i < sizeof frame / sizeof frame[0]; ++i)
        assert(frame[i] == (uint16_t)(i * 37U));
    maia_native_display_serial_command(0);
    assert(maia_native_display_scope_begin() == 0);
    assert(!maia_native_display_serial_child());
    assert(api->put_pixel(1279, 0, 0x4321) == 0);
    assert(maia_native_display_scope_end() == 0 && frame[0] == 0x4321);
    assert(maia_native_display_wallpaper(path) == 0 && opens == 5);
    api->sync();
    assert(frame[0] == 0x5555);

    /* A failed replacement must report an error and unwind the child.
     * The parent must still be able to reload the real wallpaper. */
    maia_native_display_serial_command(1);
    assert(maia_native_display_scope_begin() == 0);
    assert(api->acquire_exclusive() == 0);
    assert(api->put_pixel(1279, 0, 0x1234) == 0);
    fail_replace = 1;
    assert(maia_native_display_scope_end() < 0 && !lease_active);
    assert(!maia_native_display_serial_child() && exclusive_value == 1);
    maia_native_display_serial_command(0);
    fail_replace = 0;
    assert(maia_native_display_wallpaper(path) == 0 && opens == 6);
    api->sync();
    assert(frame[0] == 0x5555);
    assert(maia_native_display_scope_end() == 0);

    memset(frame, 0, sizeof frame);
    lease_active=lease_begins=lease_publishes=exclusive_calls=0;
    exclusive_value=begin_fails=publish_fails=0;
    console_log[0]='\0';

    assert(api->put_pixel(0,0,0xFFFFU)<0&&lease_begins==0);
    assert(api->acquire_exclusive()==0&&exclusive_calls==1&&exclusive_value==1);
    assert(api->fill_rect(4,4,0,2,0x1111U)==0&&lease_begins==0);
    assert(api->fill_rect(-1,-1,3,3,0x1234U)==0&&lease_begins==1);
    assert(frame[1279U*720U]==0x1234U&&frame[1279U*720U+1U]==0x1234U);
    assert(frame[1278U*720U]==0x1234U&&frame[1278U*720U+1U]==0x1234U);
    assert(api->put_pixel(1279,719,0x07E0U)==0&&frame[719U]==0x07E0U);
    assert(api->put_pixel(-1,0,0)<0&&api->put_pixel(0,720,0)<0);
    assert(api->fill_rect(0,0,-1,2,0)<0);
    api->sync();assert(lease_publishes==1&&!lease_active);
    assert(box[0]==0&&box[1]==0&&box[2]==720&&box[3]==1280);

    assert(api->acquire_exclusive()==0&&exclusive_calls==1);
    assert(api->fill_rect(10,10,2,2,0xF800U)==0);
    assert(api->release_exclusive()==0&&exclusive_calls==1&&exclusive_value==1);
    assert(lease_active&&lease_publishes==1);
    api->sync();assert(!lease_active&&lease_publishes==2);
    assert(box[0]==10&&box[1]==1268&&box[2]==12&&box[3]==1270);
    assert(api->fill_rect(20,20,1,1,0xFFFFU)==0);
    assert(api->release_exclusive()==0&&exclusive_calls==2&&exclusive_value==0);
    assert(!lease_active&&lease_publishes==3);
    assert(api->release_exclusive()<0);

    assert(api->acquire_exclusive()==0);
    begin_fails=1;
    assert(api->put_pixel(1,1,1)<0);
    api->sync();assert(strstr(console_log,"transaction failed")!=0);
    assert(api->release_exclusive()<0&&exclusive_value==1);
    begin_fails=0;
    assert(api->put_pixel(1,1,1)==0);
    publish_fails=1;
    api->sync();
    assert(api->release_exclusive()<0&&exclusive_value==1);
    return 0;
}
