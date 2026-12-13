#pragma once
#include "ui_assets.hpp"
#include "player_card.hpp"
#include <vector>
#include <cstdint>
#include <optional>

struct GameResultsState {
    std::uint64_t roundId=0, actionRevision=0;
    int roomId=-1;
    bool complete=false, leaveAllowed=false, returnAllowed=false, actionPending=false;
    std::vector<RankingPlayer> players;
};
enum class ResultsAction { None, LeaveRoom, BackToRoom };
class GameResults {
public:
    explicit GameResults(UiAssets& assets);
    void SetState(const GameResultsState& state, bool enteringResults = false);
    std::optional<int> GetSecondsRemaining() const;
    const std::vector<RankingPlayer>& GetRows() const { return state_.players; }
    bool CanLeave() const;
    bool CanReturn() const;
    ResultsAction Update();
    void CancelInteraction();
    void Draw(const char* status, Color statusColor) const;
private:
    void StartCountdown(); // local display estimate only; never changes permissions/screens
    GameResultsState state_;
    bool localPending_=false;
    std::optional<double> countdownDeadline_;
    PlayerCard card_;
    Button leave_, back_;
    const Font& font_;
    const Font& titleFont_;
    const std::array<CharacterSprite,ROOM_CHARACTER_COUNT>& sprites_;
};
