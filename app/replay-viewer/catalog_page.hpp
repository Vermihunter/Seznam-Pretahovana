#pragma once
#include "widget.hpp"

#include <functional>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/comboboxtext.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/liststore.h>
#include <gtkmm/treeview.h>
#include <replay/catalog.hpp>

class CatalogPage {
public:
    using Open = std::function<void(const std::string&, const std::string&)>;
    explicit CatalogPage(Open open);
    Gtk::Box& view() {
        return *widget<Gtk::Box>(ui, "catalog");
    }

private:
    struct Columns : Gtk::TreeModel::ColumnRecord {
        Gtk::TreeModelColumn<int> number, stones;
        Gtk::TreeModelColumn<Glib::ustring> seat, result, score, availability;
        Columns() {
            add(number);
            add(seat);
            add(result);
            add(stones);
            add(score);
            add(availability);
        }
    } columns;
    Open open;
    Glib::RefPtr<Gtk::Builder> ui =
        Gtk::Builder::create_from_resource("/org/pretahovana/replay/catalog-page.ui");
    Gtk::ListBox* sidebar = widget<Gtk::ListBox>(ui, "collections");
    Gtk::TreeView* table = widget<Gtk::TreeView>(ui, "games");
    Gtk::ComboBoxText* result = widget<Gtk::ComboBoxText>(ui, "result_filter");
    Gtk::ComboBoxText* seat = widget<Gtk::ComboBoxText>(ui, "seat_filter");
    Gtk::Button* review = widget<Gtk::Button>(ui, "review");
    Glib::RefPtr<Gtk::ListStore> rows = Gtk::ListStore::create(columns);
    std::vector<pretahovana::replay::Collection> groups;
    const pretahovana::replay::Collection* group = nullptr;
    void select_group(int index);
    void filter();
    void selection_changed();
    void activate();
};
