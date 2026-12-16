#pragma once
#include <gtkmm/builder.h>
#include <stdexcept>
template <class T>
T* widget(const Glib::RefPtr<Gtk::Builder>& builder, const char* id) {
    T* result = nullptr;
    builder->get_widget(id, result);
    if (!result)
        throw std::runtime_error(std::string("Missing UI widget: ") + id);
    return result;
}
