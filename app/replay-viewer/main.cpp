#include "board_view.hpp"

#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/builder.h>
#include <gtkmm/drawingarea.h>
#include <iostream>
#include <memory>

int main(int argc, char** argv) {
    try {
        auto app = Gtk::Application::create(argc, argv, "org.pretahovana.replay");
        auto builder =
            Gtk::Builder::create_from_resource("/org/pretahovana/replay/replay-window.ui");
        Gtk::ApplicationWindow* window = nullptr;
        builder->get_widget("replay_window", window);
        if (!window) {
            std::cerr << "Missing replay_window in replay-window.ui\n";
            return 1;
        }
        // GtkBuilder leaves ownership of top-level windows to the caller.
        std::unique_ptr<Gtk::ApplicationWindow> owner(window);
        Gtk::DrawingArea* area = nullptr;
        builder->get_widget("board_area", area);
        if (!area) {
            std::cerr << "Missing board_area in replay-window.ui\n";
            return 1;
        }
        area->signal_draw().connect([area](const Cairo::RefPtr<Cairo::Context>& context) {
            pretahovana::replay::draw_board(context, {}, area->get_allocated_width(),
                                            area->get_allocated_height());
            return true;
        });
        window->show_all_children();
        return app->run(*window);
    } catch (const Glib::Error& error) {
        std::cerr << "Cannot launch replay viewer: " << error.what() << '\n';
        return 1;
    }
}
