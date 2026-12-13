#include "game_results.hpp"
#include "ui_color.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
namespace {
void ResultsCenter(const Font& font,const char* text,Rectangle bounds,float size,Color color) {
    const auto m=MeasureTextEx(font,text,size,2);
    DrawTextEx(font,text,{std::round(bounds.x+(bounds.width-m.x)/2),std::round(bounds.y+(bounds.height-m.y)/2)},size,2,color);
}
}
GameResults::GameResults(UiAssets& a)
    :card_(a.playerCard,a.font,&a.championCard),
     leave_(a.redButton,{246,570,216,72},"LEAVE ROOM",a.font,32,UIColors::RedButtonText),
     back_(a.blueButton,{498,570,216,72},"BACK TO ROOM",a.font,32,UIColors::ButtonText),
     font_(a.font),titleFont_(a.font8),sprites_(a.characterSprites) {}
void GameResults::CancelInteraction() {leave_.CancelPress();back_.CancelPress();}
void GameResults::StartCountdown() {countdownDeadline_=GetTime()+10.0;}
std::optional<int> GameResults::GetSecondsRemaining() const {
    if(!countdownDeadline_) return std::nullopt;
    return static_cast<int>(std::ceil(std::max(0.0,*countdownDeadline_-GetTime())));
}
void GameResults::SetState(const GameResultsState& state, bool enteringResults) {
    const bool newResults = enteringResults || state.roundId != state_.roundId ||
                            state.roomId != state_.roomId;
    if (newResults || !countdownDeadline_) StartCountdown();
    if (newResults || state.actionRevision != state_.actionRevision) {
        localPending_=false; CancelInteraction();
    }
    state_=state;
    if(!state_.complete) state_.players.clear();
    std::sort(state_.players.begin(),state_.players.end(),[](const RankingPlayer& a,const RankingPlayer& b){
        return a.rank!=b.rank ? a.rank<b.rank : a.playerId<b.playerId;
    }); // Stable display tie-break only; NEVER change Server rank numbers.
}
bool GameResults::CanLeave() const {return state_.complete && state_.leaveAllowed && !state_.actionPending && !localPending_;}
bool GameResults::CanReturn() const {return state_.complete && state_.returnAllowed && !state_.actionPending && !localPending_;}
ResultsAction GameResults::Update() {
    const bool leave=leave_.Update(CanLeave()), back=back_.Update(CanReturn());
    if(leave || back) {localPending_=true;return leave?ResultsAction::LeaveRoom:ResultsAction::BackToRoom;}
    return ResultsAction::None;
}
void GameResults::Draw(const char* status,Color statusColor) const {
    ResultsCenter(font_,"ROUND COMPLETE",{0,38,960,32},16,UIColors::WaitingText);
    ResultsCenter(titleFont_,"FINAL RANKINGS",{0,72,960,64},48,UIColors::Text);
    DrawRectangleRec({432,142,96,6},UIColors::LocalPlayer);
    const float total=state_.players.empty()?0:state_.players.size()*72+(state_.players.size()-1)*12;
    const float top=std::round(165+(345-total)/2);
    for(std::size_t i=0;i<state_.players.size();++i) {
        const auto& p=state_.players[i];
        const auto* sprite=p.characterId>=0 && p.characterId<ROOM_CHARACTER_COUNT?&sprites_[p.characterId]:nullptr;
        card_.DrawRanking({180,top+i*84},p,sprite);
    }
    if(!state_.complete || state_.players.empty()) ResultsCenter(font_,state_.complete?"NO RANKED PLAYERS":"WAITING FOR FINAL RANKINGS",
        {156,280,648,96},32,UIColors::WaitingText);
    leave_.Draw(CanLeave());back_.Draw(CanReturn());
    if(localPending_ || state_.actionPending) ResultsCenter(font_,"WAITING FOR SERVER",{180,524,280,28},16,UIColors::WaitingText);
    if(const auto seconds=GetSecondsRemaining()) {
        char timer[32]; std::snprintf(timer,sizeof timer,"TIME LEFT %02d:%02d",*seconds/60,*seconds%60);
        const Color color=*seconds==0?UIColors::TimerExpired:*seconds<=3?UIColors::TimerWarning:UIColors::Text;
        const auto size=MeasureTextEx(titleFont_,timer,24,2);
        DrawTextEx(titleFont_,timer,{std::round(780-size.x),522},24,2,color);
    }
    ResultsCenter(font_,status,{16,674,928,30},16,statusColor);
}
