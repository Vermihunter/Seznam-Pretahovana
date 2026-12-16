#include "catalog_page.hpp"

#include <cmath>
#include <cstdlib>
#include <glibmm/markup.h>

namespace {
std::string outcome(const std::string& status) {
    if (status == "won")
        return "Win";
    if (status == "lost")
        return "Loss";
    if (status == "lost_on_time")
        return "Timeout";
    return "Incomplete";
}

std::filesystem::path log_root() {
    if (auto* path = std::getenv("CLIENT_LOG_DIR"); path && *path)
        return path;
    std::error_code ec;
    if (std::filesystem::is_directory("logs", ec))
        return "logs";
    auto dir = std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
    while (!dir.empty() && dir != dir.root_path()) {
        if (std::filesystem::is_directory(dir / "logs", ec))
            return dir / "logs";
        dir = dir.parent_path();
    }
    return "logs";
}
}

CatalogPage::CatalogPage(Open callback)
    : open(std::move(callback)), groups(pretahovana::replay::discover_games(log_root())) {
    table->set_model(rows);
    auto column = [this](const char* title, const auto& value, const auto& sort) {
        auto* col = table->get_column(table->append_column(title, value) - 1);
        col->set_expand(true);
        for (auto* cell : col->get_cells())
            cell->property_ypad() = 6;
        col->set_sort_column(sort);
    };
    column("Game", columns.number, columns.number);
    column("Seat", columns.seat, columns.seat);
    auto* outcome_cell = Gtk::manage(new Gtk::CellRendererText);
    outcome_cell->property_ypad() = 6;
    auto* outcome_column = table->get_column(table->append_column("Result", *outcome_cell) - 1);
    outcome_column->add_attribute(outcome_cell->property_markup(), columns.result);
    outcome_column->set_sort_column(columns.result);
    outcome_column->set_expand(true);
    column("Stones", columns.score, columns.stones);
    column("History", columns.availability, columns.availability);
    table->get_selection()->signal_changed().connect([this] { selection_changed(); });
    table->signal_row_activated().connect([this](const auto&, auto*) { activate(); });
    review->signal_clicked().connect([this] { activate(); });
    seat->signal_changed().connect([this] { filter(); });
    result->signal_changed().connect([this] { filter(); });
    for (const auto& item : groups) {
        auto row = Gtk::Builder::create_from_resource("/org/pretahovana/replay/collection-row.ui");
        auto label = widget<Gtk::Label>(row, "collection_name");
        label->set_markup("<b>" + Glib::Markup::escape_text(item.name) + "</b>\n<small>" +
                          Glib::Markup::escape_text(item.date) + "  ·  " +
                          std::to_string(item.games.size()) + " games</small>");
        sidebar->add(*label);
    }
    sidebar->set_header_func([this](Gtk::ListBoxRow* row, Gtk::ListBoxRow* before) {
        const auto i = row->get_index();
        if (before && groups[i].competition == groups[i - 1].competition)
            return;
        auto ui_row =
            Gtk::Builder::create_from_resource("/org/pretahovana/replay/collection-row.ui");
        auto label = widget<Gtk::Label>(ui_row, "collection_name");
        label->set_markup(groups[i].competition ? "<small><b>COMPETITIONS</b></small>"
                                                : "<small><b>TRAINING</b></small>");
        label->show();
        row->set_header(*label);
    });
    sidebar->signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
        if (row)
            select_group(row->get_index());
    });
    if (!groups.empty())
        sidebar->select_row(*sidebar->get_row_at_index(0));
}

void CatalogPage::select_group(int index) {
    group = &groups.at(index);
    int wins = 0, finished = 0, total = 0;
    for (const auto& g : group->games) {
        wins += g.result == "won";
        finished += outcome(g.result) != "Incomplete";
        if (g.stones >= 0)
            total += g.stones;
    }
    const auto title =
        group->competition ? "Competition · " + group->date : group->name + " · " + group->date;
    widget<Gtk::Label>(ui, "collection_title")
        ->set_text(title + "    /    Level " + std::to_string(group->level));
    const auto rate = finished ? std::to_string(std::lround(100. * wins / finished)) + "%" : "—";
    widget<Gtk::Label>(ui, "stats")
        ->set_text(std::to_string(group->games.size()) + " games     ·     " +
                   std::to_string(wins) + " wins     ·     " + rate + " win rate     ·     " +
                   std::to_string(total) + " stones");
    filter();
}

void CatalogPage::filter() {
    if (!group)
        return;
    rows->clear();
    int index = 0;
    for (const auto& g : group->games) {
        ++index;
        const std::string side = g.seat == "first" ? "First" : g.seat == "second" ? "Second" : "—";
        auto status = outcome(g.result);
        if (seat->get_active_row_number() > 0 && seat->get_active_text().raw() != side)
            continue;
        if (result->get_active_row_number() > 0 && result->get_active_text().raw() != status)
            continue;
        auto row = *rows->append();
        row[columns.number] = index;
        row[columns.seat] = side;
        const char* color = status == "Win"       ? "#259867"
                            : status == "Loss"    ? "#d95156"
                            : status == "Timeout" ? "#d48d22"
                                                  : "#888888";
        row[columns.result] = std::string("<span foreground=\"") + color + "\">●</span>  " + status;
        row[columns.stones] = g.stones;
        row[columns.score] = g.stones < 0 ? "—" : std::to_string(g.stones);
        row[columns.availability] = g.history.empty() ? "Result only" : "Replay";
    }
    widget<Gtk::Label>(ui, "shown")->set_text(std::to_string(rows->children().size()) + " shown");
    if (!rows->children().empty())
        table->get_selection()->select(rows->children().begin());
    selection_changed();
}

void CatalogPage::selection_changed() {
    auto it = table->get_selection()->get_selected();
    bool playable = it && !group->games.at((*it)[columns.number] - 1).history.empty();
    review->set_sensitive(playable);
    widget<Gtk::Label>(ui, "availability")
        ->set_text(!it        ? "No games match these filters."
                   : playable ? "Double-click a game to replay it."
                              : "Full move history unavailable for this game.");
}

void CatalogPage::activate() {
    auto it = table->get_selection()->get_selected();
    if (!it)
        return;
    int n = (*it)[columns.number];
    const auto& g = group->games.at(n - 1);
    if (!g.history.empty())
        open(g.history.string(), group->name + " · Game " + std::to_string(n) + " / " +
                                     std::to_string(group->games.size()));
}
