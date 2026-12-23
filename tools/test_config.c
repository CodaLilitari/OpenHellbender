/* Run from the source root with
 * cc -Wall -Wextra -Isrc/engine/data tools/test_config.c src/portable/os.c src/engine/data/controls.c -o /tmp/hb-test-config && /tmp/hb-test-config
 * Uses only a private temporary INI, no game or SDL. */
#include "../src/portable/config.c"
#include <assert.h>

int main(void) {
    char file[] = "/tmp/hb-settings-XXXXXX";
    int fd = mkstemp(file);
    assert(fd >= 0);
    FILE *f = fdopen(fd, "w");
    assert(f);
    fputs("; comment\r\n[display]\r\nresolution=800x600\r\nvsync=0\r\n"
          "[hellbender]\r\nmouse=0\r\npad=0\r\n[pad]\r\nx=fire\r\nLB=none\r\ny=nonsense\r\n[custom]\r\nkeep=yes", f);
    assert(!fclose(f));
    hb_config_set_path(file);
    hb_config_t cfg;
    hb_config_defaults(&cfg);
    assert(hb_config_load(&cfg));
    assert(cfg.width == 800 && cfg.height == 600 && !cfg.pad_enabled);
    assert(!cfg.mouse && cfg.mouse_speed == 100 && !strcmp(cfg.view, "auto") && !cfg.lines && cfg.gpu && cfg.antialias == 4);
    assert(!strcmp(cfg.textures, "auto"));
    assert(!cfg.old_menus && !cfg.pad_invert && cfg.pad_does[PAD_X] == OHB_FIRE && cfg.pad_does[PAD_LB] == -1);
    assert(cfg.pad_does[PAD_Y] == k_pad_usual[PAD_Y] && cfg.pad_does[PAD_RT] == OHB_FIRE);   /* unknown, and not there: as usual */
    assert(hb_config_save(&cfg));                                    /* what nobody has chosen stays so */
    strcpy(cfg.view, "wide"), strcpy(cfg.textures, "game");
    assert(hb_config_load(&cfg) && !strcmp(cfg.view, "auto") && !strcmp(cfg.textures, "auto"));
    cfg.pad_enabled = cfg.fullscreen = cfg.mouse_look = 1;
    cfg.mouse_speed = 200, cfg.lines = 1080, cfg.gpu = 0, cfg.antialias = 2;
    strcpy(cfg.view, "wide"), strcpy(cfg.textures, "My Pack 2");     /* a folder's name: as it is */
    cfg.old_menus = cfg.pad_invert = 1, cfg.pad_does[PAD_BACK] = OHB_MINE, cfg.pad_does[PAD_RT] = -1;
    assert(hb_config_save(&cfg));
    for (int i = 0; i < 2; i++) {
        hb_config_defaults(&cfg);
        assert(hb_config_load(&cfg));
        assert(cfg.fullscreen && cfg.pad_enabled && cfg.width == 800 && cfg.height == 600);
        assert(!cfg.mouse && cfg.mouse_look && cfg.mouse_speed == 200 && !strcmp(cfg.view, "wide") && cfg.lines == 1080);
        assert(!cfg.gpu && cfg.antialias == 2 && !strcmp(cfg.textures, "My Pack 2"));
        assert(cfg.old_menus && cfg.pad_invert && cfg.pad_does[PAD_BACK] == OHB_MINE && cfg.pad_does[PAD_RT] == -1 && cfg.pad_does[PAD_X] == OHB_FIRE);
        assert(hb_config_save(&cfg));
    }
    cfg.lines = 0, strcpy(cfg.textures, "GAME");         /* as many as the window: "window" in the file */
    assert(hb_config_save(&cfg));
    cfg.lines = 1;
    assert(hb_config_load(&cfg) && !cfg.lines && !strcmp(cfg.textures, "game"));
    char text[2048] = {0};
    f = fopen(file, "r");
    assert(f && fread(text, 1, sizeof text - 1, f) > 0 && feof(f));
    assert(!fclose(f));
    assert(strstr(text, "; comment") && strstr(text, "vsync=0"));
    const char *hb = strstr(text, "[hellbender]"), *mouse = strstr(text, "\nmouse=0");   /* once, with the other host's pad= */
    assert(hb && mouse > hb && !strstr(mouse + 1, "\nmouse=") && strstr(mouse, "\npad=0") < strstr(text, "[custom]"));
    assert(strstr(text, "[custom]\r\nkeep=yes"));
    const char *pad = strstr(text, "[pad]");
    assert(pad && !strstr(pad + 1, "[pad]") && strstr(pad, "\nlb=none") && !strstr(strstr(pad, "\nlb=") + 1, "\nLB="));
    assert(strstr(hb, "\nmenus=original"));
    assert(!unlink(file));
    return 0;
}
