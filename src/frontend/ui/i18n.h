#pragma once
// Two-language string table for the Slamtilt Reborn menu.
// Strings are upper-case ASCII because they are rendered with the pixel font;
// umlauts are written as AE/OE/UE/SS.
#include <array>
#include <cstddef>
namespace slam::ui {
enum class Text : std::size_t {
  Highscores, Options, Import, Help, Credits, Quit,
  Back, Ready, NotImported, Games, Time, Best, NoScores, Hall, PressAnyKey,
  SourceSwitch, PcData, AmigaData, ClickToImport,
  HelpFlippers, HelpLaunch, HelpNudge, HelpNewGame, HelpOptions, HelpTableMenu, HelpPanel,
  HelpImport, HelpMenuNav,
  CreditsPort, CreditsOriginal, CreditsThanks, CreditsLicense,
  ImportTitle, ImportPcTitle, ImportPc1, ImportPc2, ImportPc3, ImportPc4,
  ImportAmigaTitle, ImportAmiga1, ImportAmiga2, ImportAmiga3, ImportAmiga4,
  ChooseFiles, ChooseFolder, DropHint, Reading, LastResult, ResultTable,
  StateImported, StateMissing, StateDamaged, StateUnsupported, NothingFound,
  KeyHints,
  Count
};
inline const char *tr(Text id, int language) {
  // Index 0: English, 1: Deutsch.
  static const std::array<std::array<const char *, 2>, std::size_t(Text::Count)> table{{
      {"HIGHSCORES", "BESTENLISTE"},
      {"OPTIONS", "OPTIONEN"},
      {"IMPORT", "IMPORT"},
      {"HELP", "HILFE"},
      {"CREDITS", "MITWIRKENDE"},
      {"QUIT", "BEENDEN"},
      {"BACK", "ZURUECK"},
      {"READY", "BEREIT"},
      {"NOT IMPORTED", "NICHT IMPORTIERT"},
      {"GAMES", "SPIELE"},
      {"TIME", "ZEIT"},
      {"BEST", "BESTER"},
      {"NO SCORES YET", "NOCH KEINE PUNKTE"},
      {"HALL OF FAME", "RUHMESHALLE"},
      {"PRESS ANY KEY", "BELIEBIGE TASTE"},
      {"F3 PC / AMIGA", "F3 PC / AMIGA"},
      {"PC", "PC"},
      {"AMIGA", "AMIGA"},
      {"CLICK TO IMPORT", "KLICKEN ZUM IMPORT"},
      {"SHIFT ........ FLIPPERS", "SHIFT ........ FLIPPER"},
      {"ENTER ........ LAUNCH BALL", "ENTER ........ KUGEL ABSCHIESSEN"},
      {"ALT / SPACE .. NUDGE", "ALT / LEER ... RUETTELN"},
      {"F1-F8 ........ NEW GAME, 1-8 PLAYERS", "F1-F8 ........ NEUES SPIEL, 1-8 SPIELER"},
      {"ESC .......... OPTIONS", "ESC .......... OPTIONEN"},
      {"F10 .......... BACK TO MENU", "F10 .......... ZURUECK ZUM MENUE"},
      {"F11 / F12 .... PANEL SIZE / ZOOM", "F11 / F12 .... ANZEIGE / ZOOM"},
      {"F2 OPENS THE IMPORT FOR YOUR ORIGINAL GAME.", "F2 OEFFNET DEN IMPORT FUER DEIN ORIGINALSPIEL."},
      {"ARROWS / ENTER / ESC / MOUSE / PAD", "PFEILE / ENTER / ESC / MAUS / PAD"},
      {"SLAMTILT REBORN - A NATIVE PORT", "SLAMTILT REBORN - EIN NATIVER PORT"},
      {"ORIGINAL GAME BY LIQUID DEZIGN, 1996", "ORIGINALSPIEL VON LIQUID DEZIGN, 1996"},
      {"THANKS TO EVERY ARCHIVIST OF THE ORIGINAL", "DANK AN ALLE, DIE DAS ORIGINAL BEWAHREN"},
      {"PLAY WITH YOUR OWN ORIGINAL GAME", "NUR MIT DEINEM EIGENEN ORIGINALSPIEL"},
      {"IMPORT ORIGINAL GAME", "ORIGINALSPIEL IMPORTIEREN"},
      {"PC VERSION", "PC-VERSION"},
      {"YOUR CD, A CD IMAGE (ISO, BIN/CUE)", "DEINE CD, EIN CD-ABBILD (ISO, BIN/CUE)"},
      {"OR AN ARCHIVE (ZIP, 7Z, RAR).", "ODER EIN ARCHIV (ZIP, 7Z, RAR)."},
      {"NEEDED: MAIN.DAT AND THE TABLE", "NOETIG: MAIN.DAT UND DIE TISCH-"},
      {"FILES MEAN/PIRATE/SPACE/DEMON.DAT", "DATEIEN MEAN/PIRATE/SPACE/DEMON.DAT"},
      {"AMIGA VERSION (V1.224)", "AMIGA-VERSION (V1.224)"},
      {"THE FIVE GAME DISKS AS ADF OR DMS,", "DIE FUENF SPIELDISKETTEN ALS ADF ODER"},
      {"ALSO INSIDE A ZIP,", "DMS, AUCH IN EINEM ZIP,"},
      {"OR A WHDLOAD / HARD DISK INSTALL", "ODER EINE WHDLOAD- / FESTPLATTEN-"},
      {"(LHA OR ZIP).", "INSTALLATION (LHA ODER ZIP)."},
      {"CHOOSE FILES", "DATEIEN WAEHLEN"},
      {"CHOOSE FOLDER", "ORDNER WAEHLEN"},
      {"OR DROP FILES ONTO THIS WINDOW", "ODER DATEIEN INS FENSTER ZIEHEN"},
      {"READING YOUR FILES", "DATEIEN WERDEN GELESEN"},
      {"RESULT", "ERGEBNIS"},
      {"TABLE", "TISCH"},
      {"OK", "OK"},
      {"MISSING", "FEHLT"},
      {"DAMAGED", "BESCHAEDIGT"},
      {"NOT SUPPORTED", "NICHT UNTERSTUETZT"},
      {"NO SLAM TILT GAME FILES FOUND", "KEINE SLAM-TILT-SPIELDATEIEN GEFUNDEN"},
      {"ARROWS SELECT - ENTER START - F2 IMPORT - O OPTIONS",
       "PFEILE WAEHLEN - ENTER START - F2 IMPORT - O OPTIONEN"},
  }};
  return table[std::size_t(id)][language == 1 ? 1 : 0];
}
} // namespace slam::ui
