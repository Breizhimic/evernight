#pragma once

#include "core/audio.h"
#include "core/controls.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace core {

// Boîte de dialogue (en bas de l'écran, style du menu) : qui parle, ce qu'il
// dit, et des réponses au choix (« Commerce », « Travail », « Accepter »...).
// Le jeu est en pause. Clavier : haut / bas (ou Avancer / Reculer), Entrée
// ou Interagir pour choisir, 1 à 4 pour choisir directement, Échap pour
// fermer. Souris : survol et clic.
class DialogBox {
public:
    bool load(const std::string& fontPath);
    void unload();
    void setAudio(Audio* audio) { audio_ = audio; }

    void open(const std::string& speaker, const std::string& text, const std::vector<std::string>& options);
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    // Réponse choisie à cette image (la boîte se ferme), kNone : rien,
    // kClosed : fermée sans répondre.
    static constexpr int kNone = -1, kClosed = -2;
    int update(const Controls& controls);
    void draw() const;

private:
    struct Layout {
        float k;
        Rectangle frame;
        std::vector<std::string> lines;   // texte coupé
        float textSize, lineH, optionH, optionsY;
    };
    Layout layout() const;
    Rectangle optionRect(const Layout& l, int i) const;
    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;

    Audio* audio_ = nullptr;
    Font font_{};
    bool open_ = false;
    std::string speaker_, text_;
    std::vector<std::string> options_;
    int focus_ = 0, hover_ = -1;
};

// Journal des quêtes (touche J) : les quêtes en cours à gauche, la fiche de
// celle choisie à droite (donneur, objectif, où aller, récompense). Le jeu
// est en pause. Entrée (ou un clic sur la ligne déjà choisie) : suivre cette
// quête ; Suppr deux fois : l'abandonner.
class JournalScreen {
public:
    struct Entry {
        std::string title;
        std::string giver;       // « Forgeron · Newleigh »
        std::string objective;
        std::string where;       // « À 1,2 km au nord-est »
        std::string reward;      // « 80 or + Potion de soin »
        std::string chapter;     // histoire : « Histoire · La Cloche des morts » (vide : quête ordinaire)
        bool marked = true;   // objectif sur les cartes
        bool ready = false;      // il reste à revenir voir le donneur
        bool followed = false;   // quête suivie : son chemin est tracé sur les cartes
        bool taken = true;       // faux : le chapitre suivant, pas encore demandé (rien à abandonner)
    };
    // Entrée du codex connue (core::Lore).
    struct Note {
        std::string group, title, text;
    };
    enum class Command { None, Close, Abandon, Follow };

    bool load(const std::string& fontPath);
    void unload();
    void setAudio(Audio* audio) { audio_ = audio; }

    void open();
    bool isOpen() const { return open_; }
    void close() { open_ = false; }
    // Deux onglets : les quêtes (count lignes) et le codex (notes entrées
    // connues) ; Tab, ← → ou un clic passent de l'un à l'autre.
    Command update(const Controls& controls, int count, int abandonable, int notes);
    int selected() const { return focus_; }
    void draw(const std::vector<Entry>& entries, int finished, const std::vector<Note>& notes, int noteTotal) const;

private:
    void text(const std::string& s, Vector2 at, float size, Color color) const;
    float measure(const std::string& s, float size) const;
    Rectangle frame(float& k) const;
    Rectangle rowRect(const Rectangle& f, float k, int i) const;
    Rectangle tabRect(const Rectangle& f, float k, int i) const;
    Rectangle listRect(const Rectangle& f, float k) const;
    Rectangle noteRect(const Rectangle& f, float k, int row) const;   // row : ligne visible
    int noteRows(const Rectangle& f, float k) const;
    void drawCodex(const Rectangle& f, float k, const std::vector<Note>& notes, int noteTotal) const;

    Audio* audio_ = nullptr;
    Font font_{};
    bool open_ = false;
    int focus_ = 0;
    bool confirmAbandon_ = false;   // Suppr appuyé une fois
    bool codex_ = false;            // onglet du codex
    int noteFocus_ = 0, noteScroll_ = 0;   // entrée choisie, première ligne visible
};

}  // namespace core
