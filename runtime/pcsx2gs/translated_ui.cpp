// Stop 84: the Insert menu in the system's language. The menu is written in English; this is pcsx2gs.dll's table of
// drawing functions (pcsx2gs_api.h Pcsx2GsUi) with the ones that take text put behind the translations
// (runtime/translations.cpp), so ingame_menu.cpp and controls_diagram.cpp only translate what they put together from
// pieces. In English it is the DLL's own table.
#include "pcsx2gs_api.h"
#include "../system_language.h"
#include "../translations.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    const Pcsx2GsUi *g_real = nullptr;

    // "label###id": only the label.
    std::string button(const char *label)
    {
        const char *const id = std::strstr(label, "###");
        return id ? ps2tkTr(std::string(label, id).c_str()) + std::string(id) : std::string(ps2tkTr(label));
    }
    // ps2tkTr gives its argument back when there is no translation, so the pointers stay good as long as the items.
    std::vector<const char *> all(const char *const *items, int count)
    {
        std::vector<const char *> out;
        for (int i = 0; i < count; ++i)
            out.push_back(ps2tkTr(items[i]));
        return out;
    }

    const Pcsx2GsUi &table()
    {
        static Pcsx2GsUi t;
        t = *g_real;
        t.text = [](const char *s) { g_real->text(ps2tkTr(s)); };
        t.text_wrapped = [](const char *s) { g_real->text_wrapped(ps2tkTr(s)); };
        t.text_colored = [](uint32_t rgba, const char *s) { g_real->text_colored(rgba, ps2tkTr(s)); };
        t.separator_text = [](const char *s) { g_real->separator_text(ps2tkTr(s)); };
        t.note = [](const char *s) { g_real->note(ps2tkTr(s)); };
        t.begin_tab_selected = [](const char *label, int select) { return g_real->begin_tab_selected(ps2tkTr(label), select); };
        t.selector = [](const char *label, int *current, const char *const *items, int count) {
            return g_real->selector(ps2tkTr(label), current, all(items, count).data(), count);
        };
        t.slider = [](const char *label, int *value, int min, int max, int step, const char *format) {
            return g_real->slider(ps2tkTr(label), value, min, max, step, format);
        };
        t.wide_button = [](const char *label, float width) { return g_real->wide_button(button(label).c_str(), width); };
        t.help_tooltip = [](const char *s) { g_real->help_tooltip(ps2tkTr(s)); };
        t.help_column = [](const char *title, const char *s) { g_real->help_column(ps2tkTr(title), ps2tkTr(s)); };
        if (t.version >= 5u)
            t.draw_text = [](float x, float y, float size, uint32_t rgba, uint32_t flags, const char *s) {
                g_real->draw_text(x, y, size, rgba, flags, ps2tkTr(s));
            };
        if (t.version >= 6u)
            t.popup_list = [](const char *id, const char *title, const char *const *items, int count, int current) {
                return g_real->popup_list(id, ps2tkTr(title), all(items, count).data(), count, current);
            };
        if (t.version >= 7u)
            t.text_box = [](const char *id, char *buf, int size, float rows, const char *hint, uint32_t flags) {
                return g_real->text_box(id, buf, size, rows, ps2tkTr(hint), flags);
            };
        return t;
    }
}

const Pcsx2GsUi *ps2tkTranslatedUi(const Pcsx2GsUi *ui)
{
    if (systemLanguage() == SystemLanguage::English)
        return ui;
    g_real = ui;
    return &table();
}
