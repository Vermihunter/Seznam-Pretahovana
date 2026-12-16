#include "board_view.hpp"
#include "catalog_page.hpp"
#include "widget.hpp"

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
#include <gtkmm/label.h>
#include <gtkmm/messagedialog.h>
#include <gtkmm/spinbutton.h>
#include <gtkmm/stack.h>
#include <iostream>
#include <memory>
#include <replay/playback.hpp>
#include <stdexcept>

namespace {
class Viewer {
    Glib::RefPtr<Gtk::Builder> shell =
        Gtk::Builder::create_from_resource("/org/pretahovana/replay/replay-window.ui");
    Glib::RefPtr<Gtk::Builder> builder =
        Gtk::Builder::create_from_resource("/org/pretahovana/replay/replay-page.ui");
    pretahovana::replay::Playback playback;
    sigc::connection timer;
    std::unique_ptr<Gtk::ApplicationWindow> window{
        widget<Gtk::ApplicationWindow>(shell, "replay_window")};
    Gtk::DrawingArea* area = widget<Gtk::DrawingArea>(builder, "board_area");
    Gtk::HeaderBar* header = widget<Gtk::HeaderBar>(shell, "header");

    Gtk::Stack* pages = widget<Gtk::Stack>(shell, "pages");
    Gtk::Button* back = widget<Gtk::Button>(shell, "catalog_back");
    CatalogPage catalog{
        [this](const std::string& path, const std::string& title) { load(path, title); }};

    Gtk::SpinButton* delay = widget<Gtk::SpinButton>(builder, "delay");
    Gtk::Button* play = widget<Gtk::Button>(builder, "play");
    Gtk::Button* pause = widget<Gtk::Button>(builder, "pause");
    Gtk::Button* previous = widget<Gtk::Button>(builder, "previous");
    Gtk::Button* next = widget<Gtk::Button>(builder, "next");
    Gtk::Label* number = widget<Gtk::Label>(builder, "move_number");
    Gtk::Label* player = widget<Gtk::Label>(builder, "player");
    Gtk::Label* first = widget<Gtk::Label>(builder, "first_score");
    Gtk::Label* second = widget<Gtk::Label>(builder, "second_score");

    void advance() {
        playback.next();
        refresh();
    }

    void start_playback() {
        if (timer.connected() || !playback.can_next())
            return;
        timer = Glib::signal_timeout().connect(
            [this] {
                advance();
                return playback.can_next();
            },
            static_cast<unsigned int>(delay->get_value_as_int()));
        refresh();
    }

    void pause_playback() {
        timer.disconnect();
        refresh();
    }

    void refresh() {
        play->set_sensitive(playback.can_next() && !timer.connected());
        pause->set_sensitive(playback.can_next() && timer.connected());
        previous->set_sensitive(playback.can_previous());
        next->set_sensitive(playback.can_next());
        const auto* frame = playback.current();
        if (!frame) {
            number->set_text("Move —");
            return;
        }
        number->set_text("Move " + std::to_string(playback.index()) + " / " +
                         std::to_string(playback.move_count()));
        const auto& move = frame->placement;
        if (move) {
            const std::string author =
                move->by == pretahovana::protocol::MoveAuthor::you ? "You" : "Owl";
            player->set_text(author + " · hole " + std::to_string(move->hole));
        } else {
            player->set_text("Opening");
        }
        first->set_text((playback.client_first() ? "Blue · You  " : "Blue · Owl  ") +
                        std::to_string(frame->first_count));
        second->set_text((playback.client_first() ? "Gold · Owl  " : "Gold · You  ") +
                         std::to_string(frame->second_count));
        area->queue_draw();
    }

    void load(const std::string& path, const std::string& title = {}) {
        try {
            std::ifstream input(path);
            if (!input)
                throw std::runtime_error(
                    "Check that the file exists and you have permission to read it.");
            auto history = pretahovana::replay::load_history(input);
            pretahovana::replay::Playback loaded(history);
            header->set_subtitle(title.empty() ? Glib::filename_display_basename(path)
                                               : Glib::ustring(title));
            pages->set_visible_child("replay");
            back->show();
            timer.disconnect();
            playback = std::move(loaded);
            refresh();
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
        pause_playback();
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
        pages->add(catalog.view(), "catalog");
        pages->add(*widget<Gtk::Box>(builder, "layout"), "replay");
        back->signal_clicked().connect([this] {
            pause_playback();
            pages->set_visible_child("catalog");
            header->set_subtitle("Game catalog");
            back->hide();
        });
        window->signal_hide().connect([this] { timer.disconnect(); });
        delay->signal_value_changed().connect([this] {
            if (timer.connected()) {
                timer.disconnect();
                start_playback();
            }
        });
        play->signal_clicked().connect([this] { start_playback(); });
        pause->signal_clicked().connect([this] { pause_playback(); });
        previous->signal_clicked().connect([this] {
            timer.disconnect();
            playback.previous();
            refresh();
        });
        next->signal_clicked().connect([this] {
            timer.disconnect();
            advance();
        });
        refresh();
        widget<Gtk::Button>(shell, "open_game")->signal_clicked().connect([this] {
            choose_file();
        });
        area->signal_draw().connect([this](const Cairo::RefPtr<Cairo::Context>& context) {
            const pretahovana::replay::Frame empty{};
            pretahovana::replay::draw_board(
                context, playback.current() ? *playback.current() : empty,
                area->get_allocated_width(), area->get_allocated_height());
            return true;
        });
    }

    ~Viewer() {
        timer.disconnect();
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
