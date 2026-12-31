// Exercise the desktop ABI without reading a display, file or clipboard.
#include "api.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <cstdio>

extern "C" const SlDesktop *sl_desktop_v1(size_t);
#define REQUIRE(test) do { if (!(test)) { std::fprintf(stderr,"Check failed: %s\n", #test); return 1; } } while (false)

int main() {
    REQUIRE(!sl_desktop_v1(0));
    const auto *api = sl_desktop_v1(sizeof(SlDesktop));
    REQUIRE(api && api->open(2) == 0);
    // A privacy mask failure must invalidate the entire in-progress export.
    REQUIRE(api->begin(12, 12) > 0);
    REQUIRE(api->masked(999, nullptr, 0, 0xff000000) < 0);
    REQUIRE(api->end() < 0);
    uint8_t error[128];
    REQUIRE(api->read(error, sizeof error) > 0);
    REQUIRE(api->begin(12, 12) > 0);
    const auto out = api->end();
    REQUIRE(out > 0 && api->width(out) == 12);
    api->release(out);
    // A desktop Quit is a request. Blood can decline it and continue editing.
    QCoreApplication::postEvent(QCoreApplication::instance(), new QEvent(QEvent::Quit));
    SlEvent e{};
    api->wake(500);
    api->next(&e);
    REQUIRE(e.kind == 17);
    api->wake(0);
    api->next(&e);
    REQUIRE(e.kind == 8);
    // A forced session exit must never restart the same rejected loop.
    QTimer::singleShot(0, [] { QCoreApplication::exit(0); });
    api->wake(500);
    api->next(&e);
    REQUIRE(e.kind == 18);
    api->stop();
    return 0;
}
