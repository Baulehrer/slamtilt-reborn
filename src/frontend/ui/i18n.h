#pragma once
// Minimal two-language string table for the Slamtilt Reborn menu.
// Strings are upper-case ASCII where they are rendered with the pixel font;
// the pixel font maps Ä/Ö/Ü/ß written as AE/OE/UE/SS, so no UTF-8 is needed.
#include <array>
#include <cstddef>
namespace slam::ui {
enum class Text : std::size_t {
  Play, Highscores, Options, Import, Help, Credits, Quit,
  SelectTable, Back, Start, Source, Ready, NotImported, Games, Time, Best,
  NoScores, Hall, PressAnyKey, Language,
  HelpFlippers, HelpLaunch, HelpNudge, HelpNewGame, HelpOptions, HelpTableMenu, HelpPlayers, HelpPanel,
  HelpImport1, HelpImport2, HelpImport3, HelpMenuNav,
  CreditsPort, CreditsOriginal, CreditsThanks, CreditsLicense,
  Scroller, PcData, AmigaData, SharedRules,
  Count
};
inline const char *tr(Text id, int language) {
  // Index 0: English, 1: Deutsch.
  static const std::array<std::array<const char *, 2>, std::size_t(Text::Count)> table{{
      {"PLAY", "SPIELEN"},
      {"HIGHSCORES", "BESTENLISTE"},
      {"OPTIONS", "OPTIONEN"},
      {"IMPORT DATA", "DATEN IMPORTIEREN"},
      {"HELP", "HILFE"},
      {"CREDITS", "MITWIRKENDE"},
      {"QUIT", "BEENDEN"},
      {"SELECT TABLE", "TISCH WAEHLEN"},
      {"ESC BACK", "ESC ZURUECK"},
      {"ENTER START", "ENTER STARTEN"},
      {"F3 SOURCE", "F3 QUELLE"},
      {"READY", "BEREIT"},
      {"NOT IMPORTED - PRESS F2", "NICHT IMPORTIERT - F2 DRUECKEN"},
      {"GAMES", "SPIELE"},
      {"TIME", "ZEIT"},
      {"BEST", "BESTER"},
      {"NO SCORES YET", "NOCH KEINE PUNKTE"},
      {"HALL OF FAME", "RUHMESHALLE"},
      {"PRESS ANY KEY", "BELIEBIGE TASTE"},
      {"LANGUAGE", "SPRACHE"},
      {"SHIFT ........ FLIPPERS", "SHIFT ........ FLIPPER"},
      {"ENTER ........ LAUNCH BALL", "ENTER ........ KUGEL ABSCHIESSEN"},
      {"ALT / SPACE .. NUDGE", "ALT / LEER ... RUETTELN"},
      {"R ............ NEW GAME", "R ............ NEUES SPIEL"},
      {"ESC .......... OPTIONS", "ESC .......... OPTIONEN"},
      {"F10 .......... BACK TO MENU", "F10 .......... ZURUECK ZUM MENUE"},
      {"F1-F8 ........ 1-8 PLAYERS", "F1-F8 ........ 1-8 SPIELER"},
      {"F11 / F12 .... PANEL SIZE / ZOOM", "F11 / F12 .... ANZEIGE / ZOOM"},
      {"F2 IMPORTS YOUR ORIGINAL GAME FILES.", "F2 IMPORTIERT DEINE ORIGINALDATEIEN."},
      {"PC: MAIN.DAT + TABLE DAT FILES", "PC: MAIN.DAT + TISCH-DAT-DATEIEN"},
      {"AMIGA: ALL FIVE RETAIL ADF DISKS", "AMIGA: ALLE FUENF ADF-DISKETTEN"},
      {"ARROWS / ENTER / ESC / MOUSE / PAD", "PFEILE / ENTER / ESC / MAUS / PAD"},
      {"NATIVE PORT - SLAMTILT REBORN", "NATIVER PORT - SLAMTILT REBORN"},
      {"ORIGINAL GAME BY LIQUID DEZIGN", "ORIGINALSPIEL VON LIQUID DEZIGN"},
      {"THANKS TO ALL AMIGA SCENE ARCHIVISTS", "DANK AN ALLE AMIGA-ARCHIVARE"},
      {"BRING YOUR OWN ORIGINAL DATA", "NUR MIT EIGENEN ORIGINALDATEN"},
      {"*** SLAMTILT REBORN *** FOUR TABLES - MEAN MACHINES - THE PIRATE - ACE OF SPACE - "
       "NIGHT OF THE DEMON *** ARROWS AND ENTER TO CHOOSE - F2 IMPORTS YOUR ORIGINAL DATA - "
       "F3 SWITCHES BETWEEN PC AND AMIGA DATA - O OPENS THE OPTIONS *** GREETINGS TO EVERY "
       "PINBALL WIZARD STILL FLIPPING IN THE NINETIES ***      ",
       "*** SLAMTILT REBORN *** VIER TISCHE - MEAN MACHINES - THE PIRATE - ACE OF SPACE - "
       "NIGHT OF THE DEMON *** PFEILE UND ENTER ZUM WAEHLEN - F2 IMPORTIERT DEINE ORIGINALDATEN - "
       "F3 WECHSELT ZWISCHEN PC- UND AMIGA-DATEN - O OEFFNET DIE OPTIONEN *** GRUESSE AN ALLE "
       "FLIPPERFANS, DIE NOCH IMMER IN DEN NEUNZIGERN FLIPPERN ***      "},
      {"PC", "PC"},
      {"AMIGA", "AMIGA"},
      {"SHARED NATIVE RULES", "GEMEINSAME NATIVE REGELN"},
  }};
  return table[std::size_t(id)][language == 1 ? 1 : 0];
}
} // namespace slam::ui
