#include <furi.h>
#include <furi_hal.h>
#include <gui/gui.h>
#include <gui/view.h>
#include <gui/view_dispatcher.h>
#include <gui/modules/text_input.h>
#include <stdlib.h>
#include <string.h>

#define VIEW_BROWSER 0
#define VIEW_URL 1
#define PAGE_CAPACITY 768
#define URL_CAPACITY 192

typedef struct {
    ViewDispatcher* dispatcher;
    View* browser_view;
    TextInput* text_input;
    FuriHalSerialHandle* serial;
    char url[URL_CAPACITY];
    char input[URL_CAPACITY];
    char page[PAGE_CAPACITY];
    size_t page_length;
    size_t scroll;
    bool receiving;
} PocketBrowse;

static size_t page_line_count(const PocketBrowse* app) {
    size_t lines = 0;
    for(size_t i = 0; i < app->page_length; i++) {
        if(app->page[i] == '\n') lines++;
    }
    if(app->page_length && app->page[app->page_length - 1] != '\n') lines++;
    return lines;
}

static void browser_draw(Canvas* canvas, void* context) {
    PocketBrowse* app = context;
    canvas_clear(canvas);
    canvas_set_font(canvas, FontSecondary);
    canvas_draw_str(canvas, 2, 9, "PocketBrowse  OK: URL");
    canvas_draw_line(canvas, 0, 12, 127, 12);

    char line[22];
    size_t pos = 0;
    for(size_t line = 0; line < app->scroll && pos < app->page_length; line++) {
        while(pos < app->page_length && app->page[pos] != '\n') pos++;
        if(pos < app->page_length) pos++;
    }
    for(uint8_t row = 0; row < 5; row++) {
        size_t out = 0;
        while(pos < app->page_length && app->page[pos] != '\n' && out < sizeof(line) - 1) {
            if((uint8_t)app->page[pos] >= 32) line[out++] = app->page[pos];
            pos++;
        }
        line[out] = '\0';
        canvas_draw_str(canvas, 2, 23 + row * 8, line);
        if(pos < app->page_length && app->page[pos] == '\n') pos++;
    }
    canvas_draw_str(canvas, 2, 62, app->receiving ? "Loading..." : "Up/Down scroll  Back quit");
}

static bool browser_input(InputEvent* event, void* context) {
    PocketBrowse* app = context;
    if(event->type != InputTypeShort) return false;

    if(event->key == InputKeyOk) {
        strlcpy(app->input, app->url, sizeof(app->input));
        text_input_set_header_text(app->text_input, "Open URL (http only)");
        view_dispatcher_switch_to_view(app->dispatcher, VIEW_URL);
        return true;
    }
    if(event->key == InputKeyUp) {
        if(app->scroll > 0) app->scroll--;
        return true;
    }
    if(event->key == InputKeyDown) {
        if(app->scroll + 5 < page_line_count(app)) app->scroll++;
        return true;
    }
    return false;
}

static void url_result(void* context) {
    PocketBrowse* app = context;
    const char* text = app->input;
    if(text && strncmp(text, "http://", 7) == 0 && strlen(text) < sizeof(app->url)) {
        strlcpy(app->url, text, sizeof(app->url));
        app->page_length = 0;
        app->scroll = 0;
        app->receiving = true;
        const char* waiting = "Connecting to bridge...\n";
        strlcpy(app->page, waiting, sizeof(app->page));
        app->page_length = strlen(app->page);
        furi_hal_serial_tx(app->serial, (const uint8_t*)app->url, strlen(app->url));
        furi_hal_serial_tx(app->serial, (const uint8_t*)"\n", 1);
    } else {
        strlcpy(app->page, "Enter an http:// address.\n", sizeof(app->page));
        app->page_length = strlen(app->page);
    }
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_BROWSER);
}

static void serial_rx(FuriHalSerialHandle* serial, FuriHalSerialRxEvent event, void* context) {
    PocketBrowse* app = context;
    if(event != FuriHalSerialRxEventData) return;

    while(furi_hal_serial_async_rx_available(serial)) {
        char ch = (char)furi_hal_serial_async_rx(serial);
        if(ch == '\r') continue;
        if(ch == '\n') {
            if(app->page_length + 1 < sizeof(app->page)) app->page[app->page_length++] = '\n';
            app->page[app->page_length] = '\0';
            if(strstr(app->page, "END\n")) app->receiving = false;
        } else if((uint8_t)ch >= 32 && app->page_length + 1 < sizeof(app->page)) {
            app->page[app->page_length++] = ch;
            app->page[app->page_length] = '\0';
        }
    }
}

int32_t pocketbrowse_app(void* p) {
    UNUSED(p);
    PocketBrowse* app = malloc(sizeof(PocketBrowse));
    furi_check(app);
    memset(app, 0, sizeof(*app));
    strlcpy(app->url, "http://example.org/", sizeof(app->url));
    strlcpy(app->page, "Press OK to enter a URL.\nConnect the ESP32 bridge first.\n", sizeof(app->page));
    app->page_length = strlen(app->page);

    app->serial = furi_hal_serial_acquire(FuriHalSerialIdUsart);
    furi_check(app->serial);
    furi_hal_serial_init(app->serial, 115200);
    furi_hal_serial_async_rx_start(app->serial, serial_rx, app, false);

    Gui* gui = furi_record_open(RECORD_GUI);
    app->dispatcher = view_dispatcher_alloc();
    view_dispatcher_attach_to_gui(app->dispatcher, gui, ViewDispatcherTypeFullscreen);
    app->browser_view = view_alloc();
    view_set_context(app->browser_view, app);
    view_set_draw_callback(app->browser_view, browser_draw);
    view_set_input_callback(app->browser_view, browser_input);
    view_dispatcher_add_view(app->dispatcher, VIEW_BROWSER, app->browser_view);

    app->text_input = text_input_alloc();
    text_input_set_result_callback(
        app->text_input, url_result, app, app->input, sizeof(app->input), false);
    text_input_set_header_text(app->text_input, "Open URL (http only)");
    view_dispatcher_add_view(app->dispatcher, VIEW_URL, text_input_get_view(app->text_input));
    view_dispatcher_switch_to_view(app->dispatcher, VIEW_BROWSER);
    view_dispatcher_run(app->dispatcher);

    furi_hal_serial_async_rx_stop(app->serial);
    furi_hal_serial_deinit(app->serial);
    furi_hal_serial_release(app->serial);
    view_dispatcher_remove_view(app->dispatcher, VIEW_BROWSER);
    view_dispatcher_remove_view(app->dispatcher, VIEW_URL);
    view_free(app->browser_view);
    text_input_free(app->text_input);
    view_dispatcher_free(app->dispatcher);
    furi_record_close(RECORD_GUI);
    free(app);
    return 0;
}
