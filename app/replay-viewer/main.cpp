#include "board_view.hpp"

#include <fstream>
#include <glibmm/convert.h>
#include <glibmm/main.h>
#include <gtkmm/application.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/builder.h>
#include <gtkmm/button.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/filechooserdialog.h>
#include <gtkmm/headerbar.h>
#include <gtkmm/messagedialog.h>
#include <iostream>
#include <memory>
#include <replay/frames.hpp>
#include <stdexcept>

namespace {
template <class T>
T* widget(const Glib::RefPtr<Gtk::Builder>& builder, const char* id) {
    T* result = nullptr;
    builder->get_widget(id, result);
    if (!result)
        throw std::runtime_error(std::string("Missing UI widget: ") + id);
    return result;
}

class Viewer {
    Glib::RefPtr<Gtk::Builder> builder =
        Gtk::Builder::create_from_resource("/org/pretahovana/replay/replay-window.ui");
    std::vector<pretahovana::replay::Frame> frames;
    std::unique_ptr<Gtk::ApplicationWindow> window{
        widget<Gtk::ApplicationWindow>(builder, "replay_window")};
    Gtk::DrawingArea* area = widget<Gtk::DrawingArea>(builder, "board_area");
    Gtk::HeaderBar* header = widget<Gtk::HeaderBar>(builder, "header");

    void load(const std::string& path) {
        try {
            std::ifstream input(path);
            if (!input)
                throw std::runtime_error(
                    "Check that the file exists and you have permission to read it.");
            auto history = pretahovana::replay::load_history(input);
            auto next = pretahovana::replay::build_frames(history);
            header->set_subtitle(Glib::filename_display_basename(path));
            frames = std::move(next);
            area->queue_draw();
        } catch (const std::exception& e) {
            Gtk::MessageDialog error(*window,
                                     "Could not open " + Glib::filename_display_basename(path),
                                     false, Gtk::MESSAGE_ERROR, Gtk::BUTTONS_CLOSE, true);
            error.set_secondary_text(std::string(e.what()) +
                                     "\nChoose a saved game JSON file with full move history.");
            error.run();
        }
    }

    void choose_file() {
        auto ui = Gtk::Builder::create_from_resource("/org/pretahovana/replay/open-game.ui");
        std::unique_ptr<Gtk::FileChooserDialog> dialog{
            widget<Gtk::FileChooserDialog>(ui, "chooser")};
        dialog->set_transient_for(*window);
        dialog->show_all_children();
        if (dialog->run() != Gtk::RESPONSE_ACCEPT)
            return;
        auto path = dialog->get_filename();
        dialog->hide();
        load(path);
    }

public:
    Viewer() {
        widget<Gtk::Button>(builder, "open_game")->signal_clicked().connect([this] {
            choose_file();
        });
        area->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& context) {
            const pretahovana::Board<> empty;
            pretahovana::replay::draw_board(context, frames.empty() ? empty : frames.front().board,
                                            area->get_allocated_width(),
                                            area->get_allocated_height());
            return true;
        });
    }

    int run(const Glib::RefPtr<Gtk::Application>& app, const char* path) {
        window->show_all_children();
        if (path)
            Glib::signal_idle().connect_once([this, path] { load(path); });
        return app->run(*window);
    }
};
}

int main(int argc, char** argv) {
    try {
        const char* path = argc == 2 ? argv[1] : nullptr;
        int gtk_argc = 1; // The viewer handles the optional game path itself.
        auto app = Gtk::Application::create(gtk_argc, argv, "org.pretahovana.replay",
                                            Gio::APPLICATION_NON_UNIQUE);
        if (argc > 2) {
            std::cerr << "Usage: replay-viewer [game.json]\n";
            return 2;
        }
        Viewer viewer;
        return viewer.run(app, path);
    } catch (const Glib::Error& e) {
        std::cerr << "Cannot launch replay viewer: " << e.what() << '\n';
    } catch (const std::exception& e) {
        std::cerr << "Cannot launch replay viewer: " << e.what() << '\n';
    }
    return 1;
}
