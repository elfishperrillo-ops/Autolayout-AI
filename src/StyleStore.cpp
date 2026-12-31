#include "StyleStore.hpp"

#include <Geode/utils/file.hpp>
#include <algorithm>
#include <cmath>
#include <set>

using namespace geode::prelude;

namespace {
    constexpr size_t MAX_PIECES = 100;

    std::filesystem::path folder() {
        auto dir = Mod::get()->getSaveDir() / "styles";
        (void) file::createDirectoryAll(dir);
        // Geode usa asp::fs::Path; se convierte por medio de texto
        return std::filesystem::path(dir.string());
    }

    // Nombre de archivo seguro a partir del nombre del estilo
    std::filesystem::path pathFor(std::string const& name) {
        std::string safe;
        for (unsigned char c : name) safe += std::isalnum(c) ? static_cast<char>(c) : '_';
        return folder() / (safe + ".json");
    }

    double number(matjson::Value const& v, double fallback, double min, double max) {
        double n = v.asDouble().unwrapOr(fallback);
        if (!std::isfinite(n)) n = fallback;
        return std::clamp(n, min, max);
    }

    al::Rgb color(matjson::Value const& v, al::Rgb fallback) {
        if (!v.isArray() || v.size() < 3) return fallback;
        auto c = [&](int i) { return static_cast<int>(number(v[i], 0, 0, 255)); };
        return {c(0), c(1), c(2)};
    }

    matjson::Value colorJson(al::Rgb c) {
        auto a = matjson::Value::array();
        a.push(c.r);
        a.push(c.g);
        a.push(c.b);
        return a;
    }

    Result<al::Style> parse(std::string const& text) {
        auto parsed = matjson::parse(text);
        if (!parsed) return Err("El archivo no es un JSON valido");
        auto json = parsed.unwrap();

        al::Style s;
        s.name = json["name"].asString().unwrapOr("");
        if (s.name.empty() || s.name.size() > 40) return Err("Falta el nombre (max. 40 letras)");
        s.bg = color(json["bg"], s.bg);
        s.ground = color(json["ground"], s.ground);
        s.line = color(json["line"], s.line);
        s.obj = color(json["obj"], s.obj);
        char const* names[] = {"dark", "accent", "glow", "mid"};
        for (int i = 0; i < al::CHANNELS; ++i) s.channels[i] = color(json[names[i]], s.channels[i]);

        s.scene = static_cast<int>(number(json["scene"], 0, 0, 4));
        auto const& pieces = json["pieces"];
        if (s.scene > 0) return Ok(s);
        if (!pieces.isArray() || pieces.size() == 0) return Err("El estilo no tiene piezas");
        for (size_t i = 0; i < std::min(pieces.size(), MAX_PIECES); ++i) {
            auto const& p = pieces[i];
            al::Piece piece;
            piece.anchor = static_cast<al::Anchor>(static_cast<int>(number(p["anchor"], 0, 0, 4)));
            piece.id = static_cast<int>(number(p["id"], 1, 1, 4600));
            // los triggers y portales no se aceptan como decoracion
            static std::set<int> const blocked{10, 11, 12, 13, 22, 23, 24, 25, 26, 27, 28, 29, 30,
                31, 32, 33, 34, 45, 46, 47, 99, 101, 111, 286, 287, 660, 745, 747, 749, 899, 901,
                1006, 1007, 1049, 1268, 1331, 1346, 1347, 1520, 1585, 1595, 1611, 1616};
            if (blocked.count(piece.id)) continue;
            piece.dx = number(p["dx"], 0, -600, 600);
            piece.dy = number(p["dy"], 0, -300, 900);
            piece.scale = number(p["scale"], 1, .1, 8);
            piece.rot = number(p["rot"], 0, -360, 360);
            piece.z = static_cast<int>(number(p["z"], -1, -3, 9));
            piece.channel = static_cast<int>(number(p["channel"], 0, -1, al::CHANNELS - 1));
            piece.every = number(p["every"], 120, 30, 3000);
            piece.jitter = number(p["jitter"], 0, 0, 100);
            s.pieces.push_back(piece);
        }
        if (s.pieces.empty()) return Err("Ninguna pieza se puede usar");
        return Ok(s);
    }
}

namespace alstore {
    std::string toJson(al::Style const& s) {
        matjson::Value json;
        json["name"] = s.name;
        json["bg"] = colorJson(s.bg);
        json["ground"] = colorJson(s.ground);
        json["line"] = colorJson(s.line);
        json["obj"] = colorJson(s.obj);
        json["dark"] = colorJson(s.channels[0]);
        json["accent"] = colorJson(s.channels[1]);
        json["glow"] = colorJson(s.channels[2]);
        json["mid"] = colorJson(s.channels[3]);
        auto pieces = matjson::Value::array();
        for (auto const& p : s.pieces) {
            matjson::Value v;
            v["anchor"] = static_cast<int>(p.anchor);
            v["id"] = p.id;
            v["dx"] = p.dx;
            v["dy"] = p.dy;
            v["scale"] = p.scale;
            v["rot"] = p.rot;
            v["z"] = p.z;
            v["channel"] = p.channel;
            v["every"] = p.every;
            v["jitter"] = p.jitter;
            pieces.push(v);
        }
        json["pieces"] = pieces;
        json["scene"] = s.scene;
        return json.dump();
    }

    bool isBuiltin(std::string const& name) {
        for (auto const& s : al::builtinStyles())
            if (s.name == name) return true;
        return false;
    }

    std::vector<al::Style> all() {
        auto list = al::builtinStyles();
        auto files = file::readDirectory(folder().string());
        if (!files) return list;
        for (auto const& entry : files.unwrap()) {
            std::filesystem::path path(entry.string());
            if (path.extension() != ".json") continue;
            auto text = file::readString(path.string());
            if (!text) continue;
            auto style = parse(text.unwrap());
            if (style) list.push_back(style.unwrap());
        }
        return list;
    }

    al::Style active() {
        auto name = Mod::get()->getSavedValue<std::string>("active-style", "");
        auto list = all();
        for (auto const& s : list)
            if (s.name == name) return s;
        return list.front();
    }

    void setActive(std::string const& name) {
        Mod::get()->setSavedValue<std::string>("active-style", name);
    }

    Result<> save(al::Style const& style) {
        if (isBuiltin(style.name)) return Err("Ese nombre ya lo usa un estilo del mod");
        if (!file::writeString(pathFor(style.name).string(), toJson(style)))
            return Err("No se pudo guardar el archivo");
        return Ok();
    }

    Result<std::string> importJson(std::string const& text) {
        if (text.size() > 200000) return Err("El archivo es demasiado grande");
        GEODE_UNWRAP_INTO(auto style, parse(text));
        GEODE_UNWRAP(save(style));
        return Ok(style.name);
    }

    void remove(std::string const& name) {
        std::error_code ec;
        std::filesystem::remove(pathFor(name), ec);
    }
}
