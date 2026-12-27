/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/
/* The grid an emblem is drawn on, and what becomes of the drawing. */
#include "figures_test.h"

#include <fstream>

#include "edit/document.h"
#include "edit/drawing_board.h"
#include "edit/wardrobe.h"
#include "figure/figure_text.h"
#include "figure/worn.h"

namespace {

using Rows = std::vector<std::string>;

Rows rows_of(const DrawingBoard &b)
{
    return b.look("X", false).worn[0].drawing.rows;
}

/* an emblem of these rows at this place; the colours are called one and two */
Figure emblem(const Rows &rows, Place place = Place::OnChest, double wide = 8)
{
    Figure f;

    f.name = "Flag";
    f.materials = {{"one", {1, 1, 1}}, {"two", {2, 2, 2}}};
    f.worn = {{place, "Flag"}};
    f.worn[0].drawing.wide = wide;
    f.worn[0].drawing.materials = {0, 1};
    f.worn[0].drawing.rows = rows;
    return f;
}

/* as many squares to a side as the smallest board has, with these rows on top */
Rows small(Rows rows)
{
    rows.resize((size_t)DrawingBoard::LEAST, std::string((size_t)DrawingBoard::LEAST, '.'));
    return rows;
}

/* somebody who has it on, and nothing else */
Figure with_emblem(const Figure &look)
{
    Figure f;

    f.materials = look.materials;
    f.worn = look.worn;
    return f;
}

DrawingBoard small_board()
{
    DrawingBoard b;

    b.begin({}, Place::OnChest, false);
    b.resize(DrawingBoard::LEAST);
    b.settle();
    return b;
}

} // namespace

TEST_CASE("a line joins the squares the mouse skipped; all of one stroke goes back at once")
{
    DrawingBoard b = small_board();

    b.line(0, 0, 0, 0, '1');
    b.line(0, 0, 3, 3, '1');
    b.line(3, 3, 7, 3, '1');
    b.settle();
    CHECK(rows_of(b) == small({"1.......", ".1......", "..1.....", "...11111"}));
    b.line(7, 3, 12, 3, '1');
    b.line(-5, 0, -1, 0, '1');
    CHECK_MESSAGE(rows_of(b) == small({"1.......", ".1......", "..1.....", "...11111"}), "beside the board is nothing");
    b.line(0, 0, 0, 0, DrawingBoard::EMPTY);
    CHECK(b.at(0, 0) == '.');
    b.undo();
    CHECK(b.at(0, 0) == '1');
    b.undo();
    CHECK(b.empty());
    b.redo();
    b.redo();
    CHECK(rows_of(b) == small({"........", ".1......", "..1.....", "...11111"}));
    CHECK_FALSE(b.can_redo());

    /* drawing after going back forgets what was undone */
    b.undo();
    b.line(7, 7, 7, 7, '1');
    CHECK_FALSE(b.can_redo());
    /* the same colour again is no step */
    b.settle();
    b.undo();
    b.line(1, 1, 1, 1, '1');
    CHECK(b.can_redo());
}

TEST_CASE("both halves are drawn alike if one wants to")
{
    DrawingBoard b = small_board();

    b.mirrored = true;
    b.line(0, 0, 2, 0, '1');
    b.line(3, 1, 3, 1, '1');
    CHECK(rows_of(b) == small({"111..111", "...11..."}));
    b.fill(0, 0, '.');
    CHECK(rows_of(b) == small({"........", "...11..."}));
    b.mirrored = false;
    b.line(0, 0, 0, 0, '1');
    CHECK(b.at(7, 0) == '.');
}

TEST_CASE("filling goes as far as the squares are alike, and not over corners")
{
    DrawingBoard b = small_board();

    b.add_colour();
    b.line(3, 0, 3, 2, '1');
    b.line(0, 3, 2, 3, '1');
    b.settle();
    b.fill(1, 1, '2');
    CHECK(rows_of(b) == small({"2221....", "2221....", "2221....", "111....."}));
    b.undo();
    CHECK(b.at(1, 1) == '.');
    b.fill(9, 0, '2');
    b.fill(3, 0, '1');
    CHECK_MESSAGE(b.can_redo(), "neither of them was a step");
}

TEST_CASE("another number of squares: around the middle, as large as they were, and nothing is lost on the way")
{
    DrawingBoard b;

    b.begin(with_emblem(emblem({"1122112211", "2222222222"}, Place::OnChest, 5)), Place::OnChest, true);
    REQUIRE(b.side() == 10);
    CHECK_MESSAGE(b.at(0, 4) == '1', "in the middle of the height");
    CHECK(b.at(0, 5) == '2');
    b.resize(8);
    CHECK(b.side() == 8);
    CHECK(rows_of(b)[3] == "12211221");
    CHECK(b.look("X", false).worn[0].drawing.wide == doctest::Approx(4));
    b.resize(2);
    CHECK(b.side() == DrawingBoard::LEAST);
    b.resize(20);
    CHECK(rows_of(b)[9] == ".....1122112211.....");
    CHECK(b.look("X", false).worn[0].drawing.wide == doctest::Approx(10));
    b.resize(500);
    CHECK(b.side() == MOST_CELLS);
    b.undo();
    CHECK_MESSAGE(b.side() == 10, "all of it was one step");
    CHECK_FALSE(b.can_undo());
}

TEST_CASE("a colour more, up to nine; changing one is no step")
{
    DrawingBoard b = small_board();
    Material blue = b.colours()[0];

    blue.colour = {0, 0, 250};
    CHECK(b.add_colour() == 1);
    b.set_colour(1, blue);
    CHECK(b.colours()[1] == blue);
    CHECK_FALSE(b.colours()[0] == blue);
    b.undo();
    CHECK(b.colours().size() == 1);
    for (int i = 0; i < 20; i++) {
        b.add_colour();
    }
    CHECK(b.colours().size() == (size_t)DrawingBoard::MOST_COLOURS);
}

TEST_CASE("the board begins with what he has there, or empty, and can begin anew")
{
    Figure he = with_emblem(emblem({"12", "2."}, Place::OnBack, 6));
    DrawingBoard b;

    he.worn[0].drawing.up = 3;
    he.worn[0].drawing.aside = -2;
    b.begin(he, Place::OnBack, true);
    CHECK(b.side() == DrawingBoard::LEAST);
    CHECK(rows_of(b)[3] == "...12...");
    CHECK(b.colours()[1].name == "two");
    CHECK_FALSE(b.can_undo());

    const Drawing his = b.look("X", true).worn[0].drawing, others = b.look("X", false).worn[0].drawing;

    CHECK_MESSAGE(his.wide == doctest::Approx(24), "a square is still three pixels");
    CHECK(his.up == 3);
    CHECK(his.aside == -2);
    CHECK_MESSAGE(others.up == 0, "for others it lies on its usual spot");
    CHECK(others.aside == 0);

    b.begin(he, Place::OnBack, false);
    CHECK(b.empty());
    CHECK(b.side() == DrawingBoard::USUAL);
    CHECK_MESSAGE(b.look("X", true).worn[0].drawing.up == 3, "it takes the place of the other");
    CHECK(b.look("X", true).worn[0].drawing.wide == 8);
    CHECK_FALSE(b.can_undo());

    /* from the chest to a sleeve, which is narrower */
    b.begin({}, Place::OnLeftSleeve, false);
    CHECK(b.look("X", true).worn[0].drawing.wide == doctest::Approx(4.8));
    CHECK(b.look("X", true).worn[0].place == Place::OnLeftSleeve);
    b.begin_with(emblem({"11111111"}));
    CHECK(rows_of(b)[3] == "11111111");
    CHECK(b.look("X", true).worn[0].drawing.wide == doctest::Approx(4.8));
    b.begin_empty();
    CHECK(b.empty());
    b.undo();
    CHECK_FALSE(b.empty());
}

TEST_CASE("every change of the board has another number")
{
    DrawingBoard b = small_board();
    unsigned last = b.revision();
    const auto changed = [&] {
        const bool yes = b.revision() != last;

        last = b.revision();
        return yes;
    };

    b.line(0, 0, 1, 1, '1');
    CHECK(changed());
    b.line(1, 1, 2, 1, '1');
    CHECK(changed());
    b.line(1, 1, 2, 1, '1');
    CHECK_FALSE(changed());
    b.set_colour(0, {"", {1, 2, 3}});
    CHECK(changed());
    b.undo();
    CHECK(changed());
    b.redo();
    CHECK(changed());
    b.resize(12);
    CHECK(changed());
    b.resize(14);
    CHECK(changed());
    b.begin({}, Place::OnBack, false);
    CHECK(changed());
}

TEST_CASE("what somebody drew is put on as it lies and in its colours, and touches no other colour of his")
{
    Figure he = with_emblem(emblem({"1"}));
    DrawingBoard b;

    he.materials.push_back({"fur", {7, 7, 7}});
    he.parts.push_back(ball(Bone::Torso, Side::Middle, 50, 5, he.materials.size() - 1));
    he.worn[0].drawing.wide = 20;
    b.begin(he, Place::OnChest, false);
    b.line(0, 0, 0, 0, '1');
    b.set_colour(0, {"", {250, 0, 0}});
    put_drawing_on(he, b.look("Fur", true), Place::OnChest);
    REQUIRE(he.materials.size() == 2);
    CHECK(he.materials[0].colour == Colour{7, 7, 7});
    CHECK(he.materials[1].name == "fur emblem");
    CHECK(he.worn[0].drawing.wide == 8);

    /* drawn once more in another colour: that one now */
    b.set_colour(0, {"", {0, 0, 250}});
    put_drawing_on(he, b.look("Fur", true), Place::OnChest);
    REQUIRE(he.materials.size() == 2);
    CHECK(he.materials[1].colour == Colour{0, 0, 250});
}

TEST_CASE("a drawn emblem is kept with the others, but never instead of clothes")
{
    const Scratch s;
    Wardrobe w;
    DrawingBoard b;
    std::string err;
    Figure cap;

    cap.name = "Cap";
    cap.worn = {{Place::Hat, "Cap", {}, {}}};
    std::filesystem::create_directories(s.dir / "wardrobe");
    REQUIRE(save_text(look_toml(cap), s.file("wardrobe/cap.toml"), err));
    REQUIRE_MESSAGE(w.load(s.dir.string(), err), err);
    b.begin({}, Place::OnRightSleeve, false);
    b.line(0, 0, 0, 0, '1');

    CHECK(w.piece_named("Heart") == Wardrobe::Named::No);
    CHECK(w.piece_named("") == Wardrobe::Named::No);
    CHECK_MESSAGE(w.piece_named(std::string(300, 'a')) == Wardrobe::Named::No, "no file can have such a long name");
    REQUIRE_MESSAGE(w.save_emblem(b.look("Heart", false), err), err);
    CHECK(w.piece_named("heart") == Wardrobe::Named::Emblem);
    REQUIRE(w.pieces(Place::OnBack, BodyKind::Person).size() == 1);
    CHECK(w.pieces(Place::OnBack, BodyKind::Person)[0]->name == "Heart");
    b.line(1, 0, 1, 0, '1');
    REQUIRE_MESSAGE(w.save_emblem(b.look("Heart", false), err), err);
    REQUIRE(w.pieces(Place::OnBack, BodyKind::Person).size() == 1);
    CHECK(w.pieces(Place::OnBack, BodyKind::Person)[0]->worn[0].drawing.rows[0].starts_with("11."));

    CHECK(w.piece_named("Cap") == Wardrobe::Named::Clothes);
    CHECK_FALSE(w.save_emblem(b.look("cap", false), err));
    CHECK(err.find("clothing") != std::string::npos);
    CHECK(w.pieces(Place::Hat, BodyKind::Person).size() == 1);
    CHECK_FALSE(w.save_emblem(b.look("?", false), err));
    CHECK(err.find("letter") != std::string::npos);

    /* a file that can't be read may be anything */
    std::ofstream(s.file("wardrobe/odd.toml")) << "name = 3\n";
    CHECK(w.piece_named("Odd") == Wardrobe::Named::Clothes);
}
