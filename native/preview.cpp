// The stack is one tool window. Empty space between items passes clicks through.
// Blood owns the originals, the drawing history and all destructive actions.
#include "host.hpp"
#include <algorithm>
#include <QtCore/QSettings>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainterPath>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QToolTip>
#ifdef BLOODSHOT_LAYER_SHELL
#include <LayerShellQt/Window>
#endif

namespace {
constexpr int Edge = 18, Gap = 10, Width = 226, MaxHeight = 172;
enum Control { Draw, Copy, Save, Dismiss, Area, Window, Screen, Quit, More, Page, Outside };
struct Entry {
    int id;
    QImage thumbnail;
    int height;
    QRect box;
};

QRegion shape(QRect r, int radius) {
    QPainterPath p;
    p.addRoundedRect(r,radius,radius);
    return QRegion(p.toFillPolygon().toPolygon());
}

class PreviewStack final : public QWidget {
    QList<Entry> entries;
    QPointer<QScreen> target;
    QRect pager;
    int offset = 0, count = 0;
    int hover = 0, down = 0, statusId = 0;
    Control over = Outside, pressed = Outside;
    QPoint origin, start, placement;
    bool moving = false;
    QTimer timer;
    QString notice;
    bool warning = false;
    bool pending = false;

    bool left() const { return host->corner == 1 || host->corner == 3; }
    bool top() const { return host->corner <= 2; }

    void selectScreen(QScreen *next) {
        if (!next) next = qApp->primaryScreen();
        if (next == target) return;
        if (target) disconnect(target,nullptr,this,nullptr);
        target = next;
        connect(next,&QScreen::availableGeometryChanged,this,[this] { if (isVisible()) arrange(); });
    }

    void arrange() {
        if (entries.isEmpty()) { hide(); return; }
        if (!target) selectScreen(qApp->screenAt(QCursor::pos()));
        const auto space = target->availableGeometry();
        const int total = int(entries.size());
        // Keep the page size stable when scrolling between different aspect ratios.
        int tallest = 1;
        for (auto &entry : entries) {
            tallest = qMax(tallest,entry.height);
            entry.box = {};
        }
        count = qBound(1,(space.height()-2*Edge-30)/(tallest+Gap),qMin(3,total));
        offset = qBound(0,offset,total-count);
        int h = count < total ? 32 : 0;
        for (int i = 0; i < count; ++i) h += entries[offset+i].height + (i ? Gap : 0);
        int y = top() ? 0 : h;
        QRegion mask;
        for (int i = 0; i < count; ++i) {
            auto &entry = entries[offset+i];
            entry.box = {0,top() ? y : y-entry.height,Width,entry.height};
            mask += shape(entry.box,9);
            y += (entry.height+Gap)*(top()?1:-1);
        }
        pager = {};
        if (count < total) {
            pager = QRect(left() ? 0 : Width-104,top()?h-24:0,104,24);
            mask += shape(pager,12);
        }
        const auto x = left() ? space.left()+Edge : space.right()+1-Edge-Width;
        y = top() ? space.top()+Edge : space.bottom()+1-Edge-h;
        placement = {x,y};
        resize(Width,h);
        setMask(mask);
#ifdef BLOODSHOT_LAYER_SHELL
        if (qApp->platformName().startsWith("wayland")) {
            using Layer = LayerShellQt::Window;
            if (!windowHandle()) winId();
            auto *layer = Layer::get(windowHandle());
            layer->setScope("bloodshot-previews");
            layer->setKeyboardInteractivity(Layer::KeyboardInteractivityNone);
            layer->setProperty("activateOnShow",false);
            layer->setLayer(Layer::LayerOverlay);
            layer->setExclusiveZone(0);
            layer->setMargins({Edge,Edge,Edge,Edge});
            layer->setAnchors(Layer::Anchors(top()?Layer::AnchorTop:Layer::AnchorBottom)
                              | (left()?Layer::AnchorLeft:Layer::AnchorRight));
            layer->setDesiredSize(size());
        } else
#endif
        move(x,y);
        if (!isVisible()) show();
        if (!qApp->platformName().startsWith("wayland")) raise();
        hover = 0;
        over = Outside;
        update();
    }

    void anchor(int value, QScreen *where = nullptr) {
        if (where) selectScreen(where);
        host->corner = value;
        QSettings().setValue("previewCorner",value);
        arrange();
    }
    void scroll(int delta) {
        if (count == entries.size()) return;
        const int last = int(entries.size()) - count;
        offset = offset+delta > last ? (offset == last ? 0 : last)
               : offset+delta < 0 ? (offset == 0 ? last : 0) : offset+delta;
        arrange();
    }
    static QRect button(QRect r, Control action) {
        const int y = r.bottom()-38;
        switch (action) {
        case Draw: return {r.x()+7,y,68,32};
        case Copy: return {r.x()+77,y,34,32};
        case Save: return {r.x()+113,y,34,32};
        case Area: return {r.x()+150,y,34,32};
        case More: return {r.x()+185,y,34,32};
        case Dismiss: return {r.right()-30,r.y()+6,25,25};
        default: return {};
        }
    }
    Control hit(QPoint pos, int &id) const {
        id = 0;
        if (pager.contains(pos)) return Page;
        for (int i = 0; i < count; ++i) {
            const Entry &entry = entries[offset+i];
            if (!entry.box.contains(pos)) continue;
            id = entry.id;
            for (auto action : {Copy,Save,Dismiss,Area,More})
                if (button(entry.box,action).contains(pos)) return action;
            return Draw;
        }
        return Outside;
    }
    void track(QPoint pos) {
        int id = 0;
        const auto action = hit(pos,id);
        if (hover == id && over == action) return;
        hover = id;
        over = action;
        QToolTip::hideText();
        update();
    }
    void menu(int id, QPoint pos) {
        QMenu menu(this);
        auto choice = [&menu](const QString &label, Control c) { menu.addAction(label)->setData(int(c)); };
        choice("Draw",Draw);
        choice("Copy",Copy);
        choice("Save as…",Save);
        choice("Dismiss",Dismiss);
        menu.addSeparator();
        choice("Capture area",Area);
        choice("Capture window",Window);
        choice("Capture screen",Screen);
        menu.addSeparator();
        auto *corners = menu.addMenu("Preview corner");
        int i = 0;
        for (auto label : {"Top left","Top right","Bottom left","Bottom right"}) {
            auto *item = corners->addAction(label);
            item->setCheckable(true);
            item->setChecked(++i == host->corner);
            item->setData(100+i);
        }
        menu.addSeparator();
        choice("Quit Bloodshot",Quit);
        auto *selected = menu.exec(pos);
        if (!selected || !selected->data().isValid()) return;
        int action = selected->data().toInt();
        if (action > 100) anchor(action-100);
        else host->win.post({PreviewAction,action,0,id});
    }

    static void icon(QPainter &p, QRectF r, const QString &name, int size) {
        drawIcon(p,QRectF(r.center()-QPointF(size/2.,size/2.),QSizeF(size,size)),name,0xfffafafa);
    }
    void actions(QPainter &p, QRect r) {
        p.setPen(QColor(255,255,255,48));
        p.setBrush(QColor(24,25,29,245));
        p.drawRoundedRect(QRectF(4,r.bottom()-41,Width-8,38),7,7);
        p.setPen(Qt::NoPen);
        for (Control a : {Draw,Copy,Save,Area,More,Dismiss}) {
            const auto b = button(r,a);
            if (over == a || a == Dismiss) {
                p.setBrush(over == a ? QColor(a == Dismiss ? "#bd423e" : "#45464c") : QColor(24,25,29,224));
                p.drawRoundedRect(b,a == Dismiss ? 13 : 5,a == Dismiss ? 13 : 5);
            }
            if (a == Draw) {
                icon(p,b.adjusted(0,0,-40,0),"pencil",15);
                p.setFont(face(12,580));
                p.setPen(Qt::white);
                p.drawText(b.adjusted(25,0,0,0),Qt::AlignVCenter|Qt::AlignLeft,"Draw");
                p.setPen(Qt::NoPen);
            } else if (a == More) {
                p.setBrush(Qt::white);
                for (int x : {-5,0,5}) p.drawEllipse(QPointF(b.center()+QPoint(x,0)),1.5,1.5);
            } else {
                icon(p,b,a == Copy ? "copy" : a == Save ? "download" : a == Area ? "plus" : "x",
                    a == Dismiss ? 15 : a == Area ? 18 : 16);
            }
        }
    }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (int i = 0; i < count; ++i) {
            const auto &entry = entries[offset+i];
            const auto r = entry.box;
            p.setBrush(QColor("#1f2024"));
            p.setPen(QColor("#77787d"));
            p.drawRoundedRect(QRectF(r).adjusted(.5,.5,-.5,-.5),9,9);
            p.save();
            QPainterPath clip;
            clip.addRoundedRect(r.adjusted(2,2,-2,-2),7,7);
            p.setClipPath(clip);
            const QSize fit = entry.thumbnail.size().scaled(r.size()-QSize(4,4),Qt::KeepAspectRatio);
            QRect image(QPoint(),fit);
            image.moveCenter(r.center());
            p.drawImage(image,entry.thumbnail);
            p.restore();
            if (hover == entry.id && !moving) actions(p,r);
            if (entry.id == statusId && !notice.isEmpty()) {
                const QRect msg(7,r.y()+6,Width-46,26);
                p.setPen(Qt::NoPen);
                p.setBrush(warning ? QColor("#982e24") : QColor(24,25,29,244));
                p.drawRoundedRect(msg,6,6);
                p.setFont(face(12,540));
                p.setPen(Qt::white);
                p.drawText(msg,Qt::AlignCenter,p.fontMetrics().elidedText(notice,Qt::ElideRight,msg.width()-12));
            }
        }
        if (!pager.isEmpty()) {
            p.setPen(QColor("#64656b"));
            p.setBrush(QColor(over == Page ? "#45464c" : "#202125"));
            p.drawRoundedRect(QRectF(pager).adjusted(.5,.5,-.5,-.5),12,12);
            p.setPen(Qt::white);
            p.setFont(face(12,540));
            p.drawText(pager,Qt::AlignCenter,QString("%1–%2 of %3    ›").arg(offset+1).arg(offset+count).arg(entries.size()));
        }
        if (host->timings && pending) {
            if (host->captureTime.isValid()) {
                fprintf(stderr,"bloodshot.preview_ns %lld\n",static_cast<long long>(host->captureTime.nsecsElapsed()));
                host->captureTime.invalidate();
            }
            fprintf(stderr,"bloodshot.preview_ready %d\n",count);
            pending = false;
        }
    }
    bool event(QEvent *ev) override {
        if (ev->type() == QEvent::ToolTip) {
            QString hint;
            switch (over) {
            case Copy: hint = "Copy image"; break;
            case Save: hint = "Save image"; break;
            case Dismiss: hint = "Dismiss"; break;
            case Area: hint = "Capture area"; break;
            case More: hint = "More actions and preview corner"; break;
            case Page: hint = "Show more screenshots"; break;
            default: return true;
            }
            QToolTip::showText(QCursor::pos(),hint,this);
            return true;
        }
        return QWidget::event(ev);
    }
    void enterEvent(QEnterEvent *e) override { track(e->position().toPoint()); }
    void leaveEvent(QEvent *) override { track({-1,-1}); }
    void mousePressEvent(QMouseEvent *e) override {
        auto pos = e->position().toPoint();
        pressed = hit(pos,down);
        origin = e->globalPosition().toPoint();
        start = frameGeometry().topLeft();
        if (e->button() == Qt::RightButton && down) {
            const int id = down;
            pressed = Outside;
            menu(id,origin);
        } else if (e->button() != Qt::LeftButton) pressed = Outside;
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        const auto d = e->globalPosition().toPoint() - origin;
        if (pressed == Draw && e->buttons().testFlag(Qt::LeftButton) &&
            (moving || d.manhattanLength() >= QApplication::startDragDistance())) {
            moving = true;
            setCursor(Qt::ClosedHandCursor);
            if (!qApp->platformName().startsWith("wayland")) move(start+d);
            update();
        } else track(e->position().toPoint());
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        const auto action = pressed;
        pressed = Outside;
        if (moving) {
            moving = false;
            setCursor(Qt::PointingHandCursor);
            // Wayland supplies surface-local coordinates even when a compositor
            // has anchored the layer at the right or bottom screen edge.
            auto pos = qApp->platformName().startsWith("wayland")
                ? placement + e->position().toPoint() : e->globalPosition().toPoint();
            auto *screen = qApp->screenAt(pos);
            if (!screen) screen = target;
            if (!screen) screen = qApp->primaryScreen();
            auto center = screen->availableGeometry().center();
            anchor((pos.x() < center.x() ? 1 : 2) + (pos.y() < center.y() ? 0 : 2),screen);
            return;
        }
        int id;
        if (action == Outside || hit(e->position().toPoint(),id) != action || down != id) return;
        QToolTip::hideText();
        if (action == More) menu(id,e->globalPosition().toPoint());
        else if (action == Page) scroll(count);
        else host->win.post({PreviewAction,action,0,id});
    }
    void wheelEvent(QWheelEvent *e) override { scroll(e->angleDelta().y() > 0 ? 1 : -1); }
    void closeEvent(QCloseEvent *e) override { e->ignore(); host->win.post({QuitRequest}); }
public:
    PreviewStack() : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint |
                            Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus) {
        if (qApp->platformName() == "xcb") setWindowFlag(Qt::BypassWindowManagerHint);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TranslucentBackground);
#ifdef Q_OS_MACOS
        setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
        setWindowTitle("Bloodshot Previews");
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        if (!host->corner) host->corner = qBound(1,QSettings().value("previewCorner",4).toInt(),4);
        connect(qApp,&QGuiApplication::screenRemoved,this,[this](QScreen *screen) {
            if (screen == target) {
                selectScreen(qApp->primaryScreen());
                if (isVisible()) arrange();
            }
        });
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this] { notice.clear(); update(); });
    }
    void refresh() {
        if (!host->present || host->suspended || entries.isEmpty()) {
            hide();
            QToolTip::hideText();
            pressed = Outside;
            moving = false;
            notice.clear();
            down = 0;
            setCursor(Qt::PointingHandCursor);
            return;
        }
        arrange();
    }
    int put(int source, int pixels) {
        auto it = std::find_if(entries.begin(),entries.end(),[source](const Entry &e){ return e.id == source; });
        if (!pixels) {
            if (it != entries.end()) entries.erase(it);
            refresh();
            return 1;
        }
        const auto sample = host->images.value(pixels);
        if (sample.isNull()) return host->fail("Cannot find the preview image.");
        const int h = qBound(94,qRound((Width-4)*double(sample.height())/sample.width())+4,MaxHeight);
        const QSize thumb = QSize(Width-4,h-4)*2;
        // Bound work even for multi-monitor captures. Never rescale the source in place.
        QImage small = sample;
        if (small.width() > thumb.width()*2 || small.height() > thumb.height()*2)
            small = small.scaled(thumb*2,Qt::KeepAspectRatio,Qt::FastTransformation);
        if (small.width() > thumb.width() || small.height() > thumb.height())
            small = small.scaled(thumb,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        if (small.isNull()) return host->fail("Cannot allocate a preview.");
        if (it == entries.end()) {
            entries.prepend({source,small,h,{}});
            if (entries.size() == 1) selectScreen(qApp->screenAt(QCursor::pos()));
            offset = 0;
        } else *it = {source,small,h,{}};
        pending = true;
        return 1;
    }
    void status(const QString &s, bool error) {
        statusId = entries[offset].id;
        for (int i = 0; i < count; ++i)
            if (entries[offset+i].id == down) statusId = down;
        notice = s;
        warning = error;
        timer.start(error ? 4000 : 1400);
        update();
    }
};
PreviewStack *stack() { return static_cast<PreviewStack *>(host->previews.get()); }
}

void refreshPreviews() {
    if (stack()) stack()->refresh();
}
int32_t ui_preview(int32_t source, int32_t pixels) {
    if (!stack()) host->previews = std::make_unique<PreviewStack>();
    return stack()->put(source,pixels);
}
void ui_present(int32_t visible) {
    host->present = visible != 0;
    refreshPreviews();
}
void ui_status(SlBytes text, size_t n, int32_t error) {
    if (stack() && stack()->isVisible()) stack()->status(utf(text,n),error != 0);
    else if (error && host->tray && !host->win.isVisible())
        host->tray->showMessage("Bloodshot",utf(text,n),QSystemTrayIcon::Warning);
}
