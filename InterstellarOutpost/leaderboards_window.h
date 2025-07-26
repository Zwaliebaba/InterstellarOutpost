#ifndef _included_leaderboardwindow_h
#define _included_leaderboardwindow_h

#include "darwinia_window.h"
#include "game_menu.h"
#include "mainmenus.h"

class LeaderboardWindow;
class LeaderBoardListButton;

class LeaderboardLoader
{
  int m_searchIndexOffset;

  public:
    LeaderboardLoader();
    ~LeaderboardLoader();

    bool IsNewSearchNeeded();
    void DoLeaderboardSearch();

    int GetSearchOffset();

    bool ScrollUp();
    bool ScrollDown();

    bool GetRowsToShow(char* _rowsArray, int _numRows);
};

class LeaderboardWindow : public GameOptionsWindow
{
  int m_leaderboardType;
  int m_numRowsShowing;
  float m_buttonYPos;

  void SetUpBoardButton(LeaderBoardListButton* _button);

  public:
    int m_cursorPosition;
    int m_leaderboardScrollOffset;
    LeaderboardLoader m_leaderboardLoader;
    LeaderboardWindow(int _type);
    void Create() override;
    int GetLeaderboardType();

    void Update() override;
    void SetCurrentButton(EclButton* _button);

    void GetRankTextBit(unsigned _rank, char* _buffer);
};

class LeaderboardSelectionWindow : public GameOptionsWindow
{
  public:
    LeaderboardSelectionWindow();
    void Create() override;
};

#endif
