#include "game_view.hpp"
#include "ui_color.hpp"
#include "button.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <memory>

namespace {
constexpr int tilePixels = 16;
constexpr int framePixels = 24;
constexpr double frameSeconds = 0.1; // Presentation only; never affects server movement.
// Preview input cadence matches the 180ms animation; Server still owns movement rules.
constexpr double moveRepeatSeconds = 0.18; // Offline mock input only; not the animation constant.
struct DecorationTextures {
    // dizzy, bomb, horizontal fence, vertical fence, TL, BL, BR, TR, blue button.
    std::array<Texture2D, 9> textures{};
    Font buttonFont{}; // Borrowed atlas; owned by UiAssets.
    std::array<std::unique_ptr<Button>, ROOM_MAX_PLAYERS> spectatorButtons;
    std::unique_ptr<Button> deathScreenButton;
};
std::unordered_map<const GameView*, DecorationTextures> decorations;
struct SpectatorView {
    int selected = -1;
    std::optional<Vector2> lastFocus;
};
std::unordered_map<const GameView*, SpectatorView> spectators;
constexpr Color deathShade = {75, 82, 96, 128}; // #4B5260, 50% alpha.
Rectangle SpectatorButtonBounds(int slot) { return {800, 272.0f + slot * 56, 144, 48}; }
bool LocalPlayerDead(const GameViewState& state) {
    return state.localSlot >= 0 && state.localSlot < ROOM_MAX_PLAYERS && state.players[state.localSlot].dead &&
           (state.phase == Game_Start || state.phase == Game_End_Countdown || state.phase == Game_End);
}
bool CanSpectate(const GameViewState& state, int slot) {
    if (slot < 0 || slot >= ROOM_MAX_PLAYERS || slot == state.localSlot) return false;
    const auto& p = state.players[slot];
    return p.canSpectate && !p.isInvisible && p.occupied && !p.dead && p.position && p.position->x >= 0 && p.position->y >= 0 &&
           p.position->x < mapLength && p.position->y < mapLength &&
           p.characterId >= 0 && p.characterId < ROOM_CHARACTER_COUNT;
}
int SpectatedSlot(const GameView* view, const GameViewState& state) {
    const auto found = spectators.find(view);
    return LocalPlayerDead(state) && found != spectators.end() && CanSpectate(state, found->second.selected)
        ? found->second.selected : -1;
}
bool SelectSpectator(const GameView* view, const GameViewState& state, int slot) {
    if (!LocalPlayerDead(state) || !CanSpectate(state, slot)) return false;
    spectators[view].selected = slot;
    return true;
}
constexpr double dizzyFrameSeconds = 0.12;
int DizzyFrame(double time) { return static_cast<int>(time / dizzyFrameSeconds) % 3; }
bool ValidPosition(XY p) { return p.x >= 0 && p.y >= 0 && p.x < mapLength && p.y < mapLength; }
bool UseFloorB(int x, int y) {
    std::uint32_t hash = static_cast<std::uint32_t>(x) * 73856093u ^
                         static_cast<std::uint32_t>(y) * 19349663u ^ 0xB04B1234u;
    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    return hash % 100 < 15;
}

}

bool SetGameViewSpectator(GameView& view, int slot) { return SelectSpectator(&view, view.GetState(), slot); }

GameView::GameView(const Font& font, const std::array<CharacterSprite, ROOM_CHARACTER_COUNT>& standingSprites)
    : font_(font), standingSprites_(standingSprites) {}

bool GameView::Load() {
    Unload();
    // A texture tint multiplies the old RGB; a shader is required for a genuinely
    // flat #33434A silhouette while retaining the sprite's original alpha mask.
    deathShader_=LoadShaderFromMemory(nullptr,
        "#version 330\n"
        "in vec2 fragTexCoord; in vec4 fragColor;\n"
        "uniform sampler2D texture0; uniform vec3 deathInk;\n"
        "out vec4 finalColor;\n"
        "void main(){finalColor=vec4(deathInk,texture(texture0,fragTexCoord).a*fragColor.a);}\n");
    const int inkLocation=GetShaderLocation(deathShader_,"deathInk");
    if (!deathShader_.id || inkLocation<0) {
        TraceLog(LOG_ERROR,"Cannot load death silhouette shader"); Unload(); return false;
    }
    const float ink[]={51.0f/255,67.0f/255,74.0f/255};
    SetShaderValue(deathShader_,inkLocation,ink,SHADER_UNIFORM_VEC3);
    constexpr std::array<const char*, 4> paths = {{
        "client/assets/floorA.png", "client/assets/floorB.png", "client/assets/wall.png", "client/assets/box.png"
    }};
    for (std::size_t i = 0; i < paths.size(); ++i) {
        tiles_[i] = LoadTexture(paths[i]);
        if (tiles_[i].id == 0 || tiles_[i].width != tilePixels || tiles_[i].height != tilePixels) {
            TraceLog(LOG_ERROR, "Map tile must be 16x16: %s", paths[i]);
            Unload(); return false;
        }
        SetTextureFilter(tiles_[i], TEXTURE_FILTER_POINT);
    }
    constexpr std::array<const char*,7> flames={{"center","vertical","horizontal","up_end","down_end","left_end","right_end"}};
    for (std::size_t i=0;i<flames.size();++i) {
        const std::string path=std::string("client/assets/boom/")+flames[i]+".png";
        flameSheets_[i]=LoadTexture(path.c_str());
        if (!flameSheets_[i].id || flameSheets_[i].width!=48 || flameSheets_[i].height!=16) {
            TraceLog(LOG_ERROR,"Flame sheet must be three 16x16 frames: %s",path.c_str());
            Unload(); return false;
        }
        SetTextureFilter(flameSheets_[i],TEXTURE_FILTER_POINT);
    }
    crateBreakSheet_=LoadTexture("client/assets/break_box.png");
    if (!crateBreakSheet_.id || crateBreakSheet_.width!=48 || crateBreakSheet_.height!=16) {
        TraceLog(LOG_ERROR,"break_box.png must be three 16x16 frames");
        Unload(); return false;
    }
    SetTextureFilter(crateBreakSheet_,TEXTURE_FILTER_POINT);
    collisionSparkSheet_=LoadTexture("client/assets/dizzy.png");
    if (!collisionSparkSheet_.id || collisionSparkSheet_.width!=48 || collisionSparkSheet_.height!=16) {
        TraceLog(LOG_ERROR,"dizzy.png must be three 16x16 collision spark frames");
        Unload(); return false;
    }
    SetTextureFilter(collisionSparkSheet_,TEXTURE_FILTER_POINT);
    constexpr std::array<const char*, ROOM_CHARACTER_COUNT> roles = {{"coral", "honey", "sage", "mist"}};
    constexpr std::array<const char*, 3> sheets = {{"walk_up.png", "walk_down.png", "walk_side.png"}};
    for (std::size_t c = 0; c < roles.size(); ++c) {
        for (std::size_t d = 0; d < sheets.size(); ++d) {
            const std::string path = std::string("client/assets/") + roles[c] + "/" + sheets[d];
            auto& texture = walking_[c][d];
            if (FileExists(path.c_str())) texture = LoadTexture(path.c_str());
            if (texture.id != 0 && (texture.width != framePixels * 4 || texture.height != framePixels)) {
                UnloadTexture(texture); texture = {};
            }
            if (texture.id != 0) SetTextureFilter(texture, TEXTURE_FILTER_POINT);
            else TraceLog(LOG_WARNING, "Missing/invalid 96x24 walk sheet; using standing sprite: %s", path.c_str());
        }
    }
    constexpr std::array<const char*, 9> extras = {{
        "client/assets/dizzy_stars.png", "client/assets/bomb.png",
        "client/assets/fence_horizontal.png", "client/assets/fence_vertical.png",
        "client/assets/fence_corner/Layer 1.png", "client/assets/fence_corner/Layer 1 (2).png",
        "client/assets/fence_corner/Layer 1 (3).png", "client/assets/fence_corner/Layer 1 (4).png",
        "client/assets/button_blue.png"
    }};
    auto& decoration = decorations[this];
    for (std::size_t i = 0; i < extras.size(); ++i) {
        auto& texture = decoration.textures[i];
        texture = LoadTexture(extras[i]);
        const int width = i == 0 ? 72 : i == 8 ? 216 : 16;
        const int height = i == 0 ? 12 : i == 8 ? 24 : 16;
        const bool validSize = i==1 ? texture.height==16 && texture.width>=16 && texture.width%16==0 :
                                     texture.width==width && texture.height==height;
        if (!texture.id || !validSize) {
            TraceLog(LOG_ERROR, "Invalid game decoration: %s", extras[i]);
            Unload(); return false;
        }
        SetTextureFilter(texture, TEXTURE_FILTER_POINT);
        if (i==1) bombFrameCount_=texture.width/16;
    }
    decoration.buttonFont = font_;
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p)
        decoration.spectatorButtons[p] = std::make_unique<Button>(decoration.textures[8],
            SpectatorButtonBounds(p), "P" + std::to_string(p + 1), decoration.buttonFont, 16, UIColors::Text);
    decoration.deathScreenButton = std::make_unique<Button>(decoration.textures[8],
        Rectangle{800, 512, 144, 48}, "DEAD SCREEN", decoration.buttonFont, 16, UIColors::Text);
    return true;
}

void GameView::Unload() {
    if (deathShader_.id) UnloadShader(deathShader_);
    deathShader_={};
    if (collisionSparkSheet_.id) UnloadTexture(collisionSparkSheet_);
    collisionSparkSheet_={};
    for (auto& sheet : flameSheets_) { if (sheet.id) UnloadTexture(sheet); sheet={}; }
    if (crateBreakSheet_.id) UnloadTexture(crateBreakSheet_);
    crateBreakSheet_={};
    const auto decoration = decorations.find(this);
    if (decoration != decorations.end()) {
        for (const auto& texture : decoration->second.textures)
            if (texture.id) UnloadTexture(texture);
        decorations.erase(decoration);
    }
    for (auto& tile : tiles_) { if (tile.id != 0) UnloadTexture(tile); tile = {}; }
    for (auto& role : walking_) for (auto& texture : role) {
        if (texture.id != 0) UnloadTexture(texture);
        texture = {};
    }
    Reset();
}

void GameView::Reset() {
    flameSources_={}; explosionStarts_.clear();
    deaths_={};
    flames_={}; breakingCrates_={}; collisionSparks_={};
    bombVisuals_={};
    pendingEffects_.clear(); effectStageKnown_ = false; effectStage_ = lastEffectId_ = 0;
    spectators.erase(this);
    previousInputMask_ = 0; preferredInput_.reset();
    state_ = {}; motions_ = {};
    nextMoveTime_ = 0;
    minimapVisible_ = true;
}
const GameViewState& GameView::GetState() const { return state_; }

std::vector<GuiEffectEvent> GameView::TakePendingEffects() {
    std::vector<GuiEffectEvent> result;
    result.swap(pendingEffects_);
    return result;
}

std::optional<int> GameView::GetFlameFrame(XY tile) const {
    if (!ValidPosition(tile)) return std::nullopt;
    double started=flames_[tile.x][tile.y].started;
    for(const auto& source:flameSources_[tile.x][tile.y]) started=std::max(started,source.started);
    const double elapsed=GetTime()-started;
    if (started<0 || elapsed<0 || elapsed>=FLAME_ANIMATION_DURATION) return std::nullopt;
    return static_cast<int>(elapsed/EFFECT_FRAME_DURATION)%3;
}
std::optional<int> GameView::GetCrateBreakFrame(XY tile) const {
    if (!ValidPosition(tile)) return std::nullopt;
    const double started=breakingCrates_[tile.x][tile.y].started;
    const double elapsed=GetTime()-started;
    if (started<0 || elapsed<0 || elapsed>=CRATE_BREAK_DURATION) return std::nullopt;
    return std::min(2,static_cast<int>(elapsed/EFFECT_FRAME_DURATION));
}
std::optional<int> GameView::GetCollisionSparkFrame(XY tile) const {
    if (!ValidPosition(tile)) return std::nullopt;
    const double started=collisionSparks_[tile.x][tile.y].started;
    const double elapsed=GetTime()-started;
    if (started<0 || elapsed<0 || elapsed>=COLLISION_SPARK_DURATION) return std::nullopt;
    return std::min(2,static_cast<int>(elapsed/EFFECT_FRAME_DURATION));
}
unsigned GameView::GetFlameConnections(XY tile) const {
    if (!GetFlameFrame(tile)) return 0;
    unsigned mask=0;
    bool explicitGeometry=false;
    for(const auto& source:flameSources_[tile.x][tile.y]) {
        const double age=GetTime()-source.started;
        if(age>=0 && age<FLAME_ANIMATION_DURATION) {
            explicitGeometry=true; mask|=source.geometry.connections;
        }
    }
    if(explicitGeometry) return mask; // never connect adjacent, unrelated explosions
    if (GetFlameFrame({tile.x,tile.y-1})) mask|=1u<<up;
    if (GetFlameFrame({tile.x,tile.y+1})) mask|=1u<<down;
    if (GetFlameFrame({tile.x-1,tile.y})) mask|=1u<<left;
    if (GetFlameFrame({tile.x+1,tile.y})) mask|=1u<<right;
    return mask;
}
bool GameView::IsFlameCenter(XY tile) const {
    if(!ValidPosition(tile)) return false;
    for(const auto& source:flameSources_[tile.x][tile.y]) {
        const double age=GetTime()-source.started;
        if(source.geometry.is_center && age>=0 && age<FLAME_ANIMATION_DURATION) return true;
    }
    return false;
}
FlameShape GameView::SelectFlameShape(unsigned mask) {
    switch (mask) {
        case 1u<<up: return FlameShape::DownEnd;
        case 1u<<down: return FlameShape::UpEnd;
        case 1u<<left: return FlameShape::RightEnd;
        case 1u<<right: return FlameShape::LeftEnd;
        case (1u<<up)|(1u<<down): return FlameShape::Vertical;
        case (1u<<left)|(1u<<right): return FlameShape::Horizontal;
        default: return FlameShape::Center; // isolated, corner, T or cross
    }
}

std::optional<double> GameView::GetBombAge(XY tile) const {
    if (!ValidPosition(tile) || bombVisuals_[tile.x][tile.y].started<0) return std::nullopt;
    return std::max(0.0,GetTime()-bombVisuals_[tile.x][tile.y].started);
}
int GameView::SelectBombFrame(double elapsed, int frameCount) {
    if (frameCount<=1) return 0;
    const double age=std::max(0.0,elapsed);
    // Integrate the frame rate so phase remains continuous at 3s and 4s.
    // Continue the fastest loop after 5s while waiting for C to remove the bomb.
    const double frames=std::min(age,3.0)/0.20 +
        std::clamp(age-3.0,0.0,1.0)/0.12 + std::max(age-4.0,0.0)/0.08;
    return static_cast<int>(std::floor(std::fmod(frames+1e-9,frameCount)));
}
Color GameView::BombBodyTint(double elapsed) {
    if (elapsed<3.0) return WHITE;
    const double t=std::max(0.0,elapsed-3.0);
    const double ramp=BOMB_ANIMATION_DURATION-3.0;
    const double accelerated=std::min(t,ramp);
    constexpr double initialRate=1.0/0.24, finalRate=1.0/0.08; // light/dark switches per second
    const double switches=initialRate*accelerated +
        (finalRate-initialRate)*accelerated*accelerated/(2*ramp) + finalRate*std::max(0.0,t-ramp);
    return std::fmod(switches,2.0)<1.0 ? WHITE : Color{150,150,150,255};
}
std::optional<int> GameView::GetBombFrame(XY tile) const {
    const auto age=GetBombAge(tile);
    if (!age) return std::nullopt;
    return SelectBombFrame(*age,bombFrameCount_);
}

std::optional<Vector2> GameView::GetRenderedPosition(int player) const {
    if (player < 0 || player >= ROOM_MAX_PLAYERS) return std::nullopt;
    const auto& current = state_.players[player];
    if (!current.occupied || !current.position || !ValidPosition(*current.position)) return std::nullopt;
    const double now = GetTime();
    for (const auto& step : motions_[player].steps) {
        if (now >= step.end) continue;
        const float t = static_cast<float>(std::clamp((now - step.start) / (step.end - step.start), 0.0, 1.0));
        return Vector2{step.from.x + (step.to.x - step.from.x) * t,
                       step.from.y + (step.to.y - step.from.y) * t};
    }
    return Vector2{static_cast<float>(current.position->x), static_cast<float>(current.position->y)};
}

GameView::SpriteFrame GameView::SamplePlayerSprite(int player) const {
    const int role=state_.players[player].characterId;
    if (role<0 || role>=ROOM_CHARACTER_COUNT) return {};
    const auto& standing=standingSprites_[role];
    SpriteFrame result{standing.texture,standing.standingFrame};
    const auto& motion=motions_[player];
    const double now=GetTime();
    direction facing=motion.facing;
    bool moving=false;
    for(const auto& step:motion.steps) {
        if(now>=step.end) continue;
        facing=step.facing; moving=now>=step.start; break;
    }
    const int sheet=facing==up?0:facing==down?1:2;
    if(walking_[role][sheet].id) {
        const double elapsed=std::max(0.0,now-motion.walkStarted);
        const int frame=state_.phase==Game_Start && moving ? static_cast<int>(elapsed/frameSeconds)%4 : 0;
        result={walking_[role][sheet],{static_cast<float>(frame*framePixels),0,framePixels,framePixels}};
        if(facing==left) result.source.width=-result.source.width;
    }
    return result;
}
std::optional<DeathRender> GameView::GetDeathRender(int player) const {
    if(player<0 || player>=ROOM_MAX_PLAYERS) return std::nullopt;
    const auto& death=deaths_[player];
    const double age=GetTime()-death.started;
    if(death.started<0 || age<0 || age>=DEATH_ANIMATION_DURATION) return std::nullopt;
    DeathRender render{death.position,age>=0.10,255};
    if(age<0.10) render.alpha=static_cast<int>(age/0.025)%2 ? 0 : 255;
    else if(age>=0.25)
        render.alpha=static_cast<unsigned char>(std::lround(255*std::clamp((0.45-age)/0.20,0.0,1.0)));
    return render;
}

void GameView::SetState(const GameViewState& state) {
    const bool changedStage=!effectStageKnown_ || state.stageId!=effectStage_;
    if (changedStage) {
        flameSources_={}; explosionStarts_.clear();
        deaths_={};
        flames_={}; breakingCrates_={}; collisionSparks_={};
        bombVisuals_={};
        pendingEffects_.clear(); lastEffectId_ = 0;
        effectStage_ = state.stageId; effectStageKnown_ = true;
    }
    std::array<std::array<bool,mapLength>,mapLength> bombsPresent{};
    for (const XY p:state.bombs) if (ValidPosition(p)) {
        bombsPresent[p.x][p.y]=true;
        if (bombVisuals_[p.x][p.y].started<0) bombVisuals_[p.x][p.y].started=GetTime();
    }
    for (int x=0;x<mapLength;++x) for(int y=0;y<mapLength;++y)
        if (!bombsPresent[x][y]) bombVisuals_[x][y]={};
    const double effectNow=GetTime();
    for(auto& column:flameSources_) for(auto& sources:column)
        sources.erase(std::remove_if(sources.begin(),sources.end(),[&](const FlameSource& f){
            return effectNow-f.started>=FLAME_ANIMATION_DURATION;
        }),sources.end());
    for(auto i=explosionStarts_.begin();i!=explosionStarts_.end();)
        if(effectNow-i->second>=FLAME_ANIMATION_DURATION) i=explosionStarts_.erase(i); else ++i;
    for (const auto& event : state.effectEvents) if (event.event_id > lastEffectId_) {
        pendingEffects_.push_back(event);
        if (ValidPosition({event.x,event.y})) {
            if (event.type==GUI_EFFECT_EXPLOSION_TILE) {
                if(event.explosion.explosion_id && event.explosion.complete) {
                    const auto start=explosionStarts_.emplace(event.explosion.explosion_id,effectNow).first->second;
                    auto& sources=flameSources_[event.x][event.y];
                    const auto existing=std::find_if(sources.begin(),sources.end(),[&](const FlameSource& f){
                        return f.geometry.explosion_id==event.explosion.explosion_id;
                    });
                    if(existing==sources.end()) sources.push_back({event.explosion,start});
                    else existing->geometry=event.explosion;
                } else if(!event.explosion.explosion_id) flames_[event.x][event.y].started=effectNow;
            }
            else if (event.type==GUI_EFFECT_CRATE_BREAK) breakingCrates_[event.x][event.y].started=GetTime();
            else if (event.type==GUI_EFFECT_COLLISION_SPARK) collisionSparks_[event.x][event.y].started=GetTime();
        }
        lastEffectId_ = event.event_id;
    }
    auto& spectator = spectators[this];
    if (GetRenderedPosition(state_.localSlot) || SpectatedSlot(this, state_) >= 0)
        spectator.lastFocus = GetCamera().target;
    if (state.localSlot != state_.localSlot ||
        (state.localSlot >= 0 && state.localSlot < ROOM_MAX_PLAYERS && state.players[state.localSlot].occupied))
        spectator.selected = -1;
    if (state.phase != state_.phase || state.localSlot != state_.localSlot) {
        nextMoveTime_ = 0;
    }
    const double now = GetTime();
    for (std::size_t i = 0; i < state.players.size(); ++i) {
        const auto& old = state_.players[i];
        const auto& next = state.players[i];
        if(!next.dead) deaths_[i]={};
        else if(!changedStage && !old.dead && old.occupied) {
            if(const auto rendered=GetRenderedPosition(static_cast<int>(i)))
                deaths_[i]={now,*rendered,SamplePlayerSprite(static_cast<int>(i))};
        }
        auto& motion = motions_[i];
        while (!motion.steps.empty() && now >= motion.steps.front().end) motion.steps.pop_front();
        if (!next.occupied || !next.position || !ValidPosition(*next.position) ||
            !old.occupied || !old.position || !ValidPosition(*old.position) ||
            old.characterId != next.characterId || next.snapToPosition || state.phase != Game_Start || state_.phase != Game_Start) {
            motion = {}; // Spawn/round boundary: align directly, never slide from a fake origin.
            continue;
        }
        const int dx = next.position->x - old.position->x;
        const int dy = next.position->y - old.position->y;
        if (dx == 0 && dy == 0) continue; // Repeated snapshots must not restart interpolation.
        const auto facing = dx > 0 ? right : dx < 0 ? left : dy > 0 ? down : up;
        if (std::abs(dx) + std::abs(dy) != 1) {
            // Non-adjacent resync: do not invent a path through walls.
            motion = {};
            motion.facing = facing;
            continue;
        }
        if (motion.walkStarted < 0 || now - motion.lastMoveEnd > 0.08) motion.walkStarted = now;
        const double start = motion.steps.empty() ? now : motion.steps.back().end;
        motion.steps.push_back({{static_cast<float>(old.position->x), static_cast<float>(old.position->y)},
                                {static_cast<float>(next.position->x), static_cast<float>(next.position->y)},
                                facing, start, start + MOVE_ANIMATION_DURATION});
        // 180ms is the normal single-step animation, not a network speed rule.
        // Bound visual delay under faster/batched updates without discarding turns.
        constexpr double maxVisualDelay = MOVE_ANIMATION_DURATION * 2;
        if (motion.steps.back().end - now > maxVisualDelay) {
            const Vector2 visible = *GetRenderedPosition(static_cast<int>(i));
            const double factor = maxVisualDelay / (motion.steps.back().end - now);
            double cursor = now;
            for (auto& step : motion.steps) {
                const double remaining = step.end - std::max(now, step.start);
                if (&step == &motion.steps.front()) step.from = visible;
                step.start = cursor;
                step.end = cursor + remaining * factor;
                cursor = step.end;
            }
        }
        motion.lastMoveEnd = motion.steps.back().end;
        motion.facing = facing;
    }
    state_ = state; // Authoritative tiles remain unchanged by the visual interpolation.
}

void GameView::CancelInteraction() {
    const auto found = decorations.find(this);
    if (found != decorations.end()) {
        for (const auto& button : found->second.spectatorButtons) if (button) button->CancelPress();
        if (found->second.deathScreenButton) found->second.deathScreenButton->CancelPress();
    }
}

void GameView::UpdatePresentation() {
    if (IsKeyPressed(KEY_M)) minimapVisible_ = !minimapVisible_;
    if (LocalPlayerDead(state_)) {
        auto& spectator = spectators[this];
        if (!CanSpectate(state_, spectator.selected)) spectator.selected = -1;
        const auto found = decorations.find(this);
        for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
            const bool enabled = CanSpectate(state_, p);
            const bool clicked = found != decorations.end() && found->second.spectatorButtons[p]->Update(enabled);
            if (enabled && (clicked || IsKeyPressed(KEY_ONE + p))) SelectSpectator(this, state_, p);
        }
        if (found != decorations.end() && found->second.deathScreenButton->Update(spectator.selected >= 0))
            spectator.selected = -1;
        nextMoveTime_ = 0;
        return; // Local camera control only; never changes localSlot.
    }
}

MovementInput GameView::ReadMovementInput() {
    constexpr std::array<int, 4> arrows = {{KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT}};
    constexpr std::array<int, 4> wasd = {{KEY_W, KEY_S, KEY_A, KEY_D}};
    MovementInput input;
    for (int i = 0; i < 4; ++i)
        if (IsKeyDown(arrows[i]) || IsKeyDown(wasd[i]) || IsKeyPressed(arrows[i]) || IsKeyPressed(wasd[i]))
            input.held |= 1u << i;
    input.pressed = input.held & ~previousInputMask_;
    input.released = previousInputMask_ & ~input.held;
    for (int i = 0; i < 4; ++i)
        if (input.pressed & (1u << i)) { input.preferred = static_cast<direction>(i); break; }
    if (!input.preferred && preferredInput_ && (input.held & (1u << *preferredInput_))) input.preferred = preferredInput_;
    if (!input.preferred)
        for (int i = 0; i < 4; ++i)
            if (input.held & (1u << i)) { input.preferred = static_cast<direction>(i); break; }
    previousInputMask_ = input.held;
    preferredInput_ = input.preferred;
    return input;
}

std::optional<direction> GameView::Update() {
    // This scheduler is exclusively used by offline mock previews. Formal input
    // uses ReadMovementInput directly; its cadence belongs to the C host.
    UpdatePresentation();
    const auto input = ReadMovementInput();
    if (state_.phase != Game_Start || LocalPlayerDead(state_) || state_.localSlot < 0 ||
        state_.localSlot >= ROOM_MAX_PLAYERS || !state_.players[state_.localSlot].occupied) {
        nextMoveTime_ = 0;
        return std::nullopt;
    }
    const double now = GetTime();
    if (input.preferred && now >= nextMoveTime_) {
        nextMoveTime_ = now + moveRepeatSeconds;
        return input.preferred;
    }
    return std::nullopt;
}

Camera2D GameView::CalculateCamera(Vector2 focusWorld, Vector2 worldSize, Rectangle viewport) {
    (void)worldSize; // Outside the arena is now rendered as lawn rather than clamping the camera.
    Camera2D camera{};
    camera.offset = {viewport.x + viewport.width / 2, viewport.y + viewport.height / 2};
    camera.target = {std::round(focusWorld.x), std::round(focusWorld.y)};
    camera.zoom = 1; // World pixels already use 4x assets; ClientState stays in tiles.
    return camera;
}

Camera2D GameView::GetCamera() const {
    const Vector2 worldSize = {mapLength * WORLD_TILE_SIZE, mapLength * WORLD_TILE_SIZE};
    Vector2 focus = {worldSize.x / 2, worldSize.y / 2};
    const auto spectator = spectators.find(this);
    if (LocalPlayerDead(state_) && spectator != spectators.end() && spectator->second.lastFocus)
        focus = *spectator->second.lastFocus;
    const int followed = LocalPlayerDead(state_) ? SpectatedSlot(this, state_) : state_.localSlot;
    if (const auto local = GetRenderedPosition(followed))
        focus = {(local->x + 0.5f) * WORLD_TILE_SIZE, (local->y + 0.5f) * WORLD_TILE_SIZE};
    return CalculateCamera(focus, worldSize, VIEWPORT);
}

Rectangle GameView::GetVisibleWorldRect() const {
    const auto camera = GetCamera();
    return {camera.target.x + VIEWPORT.x - camera.offset.x,
            camera.target.y + VIEWPORT.y - camera.offset.y, VIEWPORT.width, VIEWPORT.height};
}

Rectangle GameView::FitMinimap(Vector2 tileDimensions, Rectangle bounds) {
    if (tileDimensions.x <= 0 || tileDimensions.y <= 0) return {bounds.x, bounds.y, 0, 0};
    float cell = std::floor(std::min(bounds.width / tileDimensions.x, bounds.height / tileDimensions.y));
    if (cell < 1) cell = std::min(bounds.width / tileDimensions.x, bounds.height / tileDimensions.y);
    const float width = cell * tileDimensions.x, height = cell * tileDimensions.y;
    return {std::round(bounds.x + (bounds.width - width) / 2),
            std::round(bounds.y + (bounds.height - height) / 2), width, height};
}

Rectangle GameView::GetMinimapMapRect() const {
    return FitMinimap({mapLength, mapLength}, {806, 70, 132, 132});
}

Rectangle GameView::GetMinimapViewportRect() const {
    const auto mini = GetMinimapMapRect();
    const auto visible = GetVisibleWorldRect();
    constexpr float world = mapLength * WORLD_TILE_SIZE;
    const float x1 = std::clamp(visible.x, 0.0f, world), y1 = std::clamp(visible.y, 0.0f, world);
    const float x2 = std::clamp(visible.x + visible.width, 0.0f, world);
    const float y2 = std::clamp(visible.y + visible.height, 0.0f, world);
    return {mini.x + x1 / world * mini.width, mini.y + y1 / world * mini.height,
            (x2 - x1) / world * mini.width, (y2 - y1) / world * mini.height};
}

std::optional<Vector2> GameView::GetMinimapPlayerPosition() const {
    return GetMinimapPlayerPosition(state_.localSlot);
}

bool GameView::IsPlayerVisible(int player) const {
    return player >= 0 && player < ROOM_MAX_PLAYERS &&
        (player == state_.localSlot || !state_.players[player].isInvisible);
}

std::optional<Vector2> GameView::GetMinimapPlayerPosition(int player) const {
    if (!IsPlayerVisible(player)) return std::nullopt;
    if (state_.players[player].dead) return std::nullopt;
    const auto local = GetRenderedPosition(player);
    if (!local) return std::nullopt;
    const auto mini = GetMinimapMapRect();
    return Vector2{mini.x + (local->x + 0.5f) / mapLength * mini.width,
                   mini.y + (local->y + 0.5f) / mapLength * mini.height};
}

std::vector<Vector2> GameView::GetMinimapBombPositions() const {
    std::vector<Vector2> markers;
    const auto visible = GetVisibleWorldRect();
    const auto mini = GetMinimapMapRect();
    for (const auto& b : state_.bombs) {
        if (b.x < 0 || b.y < 0 || b.x >= mapLength || b.y >= mapLength) continue;
        // Match the tile sprite's intersection with the current camera viewport.
        const Rectangle tile = {float(b.x * WORLD_TILE_SIZE), float(b.y * WORLD_TILE_SIZE), WORLD_TILE_SIZE, WORLD_TILE_SIZE};
        if (CheckCollisionRecs(tile, visible))
            markers.push_back({std::round(mini.x + (b.x + 0.5f) / mapLength * mini.width),
                               std::round(mini.y + (b.y + 0.5f) / mapLength * mini.height)});
    }
    return markers;
}

bool GameView::IsMinimapVisible() const { return minimapVisible_; }

void GameView::Draw(const char* status, Color statusColor) const {
    constexpr int scale = WORLD_TILE_SIZE / tilePixels;
    const auto centeredLabel = [&](const char* text, float y, Color color = UIColors::SecondaryText) {
        const auto measured = MeasureTextEx(font_, text, 24, 2);
        DrawTextEx(font_, text, {std::round((960 - measured.x) / 2), y}, 24, 2, color);
    };
    if (!state_.map) { centeredLabel("WAITING FOR MAP", 340); return; }
    const auto& map = *state_.map;
    const int watched = SpectatedSlot(this, state_);
    const std::string spectatorHeading = watched >= 0 ? "DEAD / WATCHING P" + std::to_string(watched + 1) : "DEAD / SPECTATOR";
    const char* heading = LocalPlayerDead(state_) ? spectatorHeading.c_str() :
                          state_.phase == Game_Start_Countdown ? "GET READY" :
                          (state_.phase == Game_End_Countdown || state_.phase == Game_End) ? "GAME ENDED" : "BOMBERMAN";
    DrawTextEx(font_, heading, {VIEWPORT.x, 8}, 24, 2, UIColors::Text);
    DrawRectangleRec({VIEWPORT.x - 3, VIEWPORT.y - 3, VIEWPORT.width + 6, VIEWPORT.height + 6}, UIColors::Text);
    DrawRectangleRec(VIEWPORT, UIColors::Panel);
    const auto camera = GetCamera();
    const auto visible = GetVisibleWorldRect();
    BeginScissorMode(static_cast<int>(VIEWPORT.x), static_cast<int>(VIEWPORT.y),
                     static_cast<int>(VIEWPORT.width), static_cast<int>(VIEWPORT.height));
    BeginMode2D(camera);
    // Include negative/outside tiles so the camera can follow right up to the fence.
    const int minX = static_cast<int>(std::floor(visible.x / WORLD_TILE_SIZE));
    const int minY = static_cast<int>(std::floor(visible.y / WORLD_TILE_SIZE));
    const int maxX = static_cast<int>(std::ceil((visible.x + visible.width) / WORLD_TILE_SIZE));
    const int maxY = static_cast<int>(std::ceil((visible.y + visible.height) / WORLD_TILE_SIZE));
    const auto decoration = decorations.find(this);
    const auto drawTile = [&](Texture2D texture, int x, int y) {
        DrawTexturePro(texture, {0, 0, 16, 16},
            {static_cast<float>(x * WORLD_TILE_SIZE), static_cast<float>(y * WORLD_TILE_SIZE),
             WORLD_TILE_SIZE, WORLD_TILE_SIZE}, {0, 0}, 0, WHITE);
    };
    for (int y = minY; y < maxY; ++y) for (int x = minX; x < maxX; ++x) {
        const Rectangle dest = {static_cast<float>(x * WORLD_TILE_SIZE), static_cast<float>(y * WORLD_TILE_SIZE),
                                WORLD_TILE_SIZE, WORLD_TILE_SIZE};
        if (!CheckCollisionRecs(dest, visible)) continue;
        const Rectangle source = {0, 0, tilePixels, tilePixels};
        DrawTexturePro(tiles_[UseFloorB(x, y) ? 1 : 0], source, dest, {0, 0}, 0, WHITE);
        if (!ValidPosition({x, y})) continue;
        const auto cell = map[x][y];
        if (cell == wall || cell == weakwall)
            DrawTexturePro(tiles_[cell == wall ? 2 : 3], source, dest, {0, 0}, 0, WHITE);
    }
    if (decoration != decorations.end()) {
        const auto& extra = decoration->second.textures;
        // Fence occupies an OUTSIDE ring; the existing playable grid is unchanged.
        for (int i = 0; i < mapLength; ++i) {
            drawTile(extra[2], i, -1); drawTile(extra[2], i, mapLength);
            drawTile(extra[3], -1, i); drawTile(extra[3], mapLength, i);
        }
        drawTile(extra[4], -1, -1); drawTile(extra[5], -1, mapLength);
        drawTile(extra[6], mapLength, mapLength); drawTile(extra[7], mapLength, -1);
        for (const XY p : state_.bombs) if (const auto frame=GetBombFrame(p)) {
            const Rectangle dest={static_cast<float>(p.x*WORLD_TILE_SIZE),static_cast<float>(p.y*WORLD_TILE_SIZE),WORLD_TILE_SIZE,WORLD_TILE_SIZE};
            // Verified artwork: rows 0..4 contain the fuse, body starts at row 5.
            // Keep fuse colours unchanged; only the bomb body flashes.
            constexpr float fuseRows=5;
            DrawTexturePro(extra[1],{static_cast<float>(*frame*16),0,16,fuseRows},
                {dest.x,dest.y,dest.width,fuseRows*scale},{0,0},0,WHITE);
            DrawTexturePro(extra[1],{static_cast<float>(*frame*16),fuseRows,16,16-fuseRows},
                {dest.x,dest.y+fuseRows*scale,dest.width,(16-fuseRows)*scale},
                {0,0},0,BombBodyTint(*GetBombAge(p)));
        }
    }
    // Render ONLY confirmed event cells. Neighbour tests choose artwork, never
    // add tiles or consult the map to simulate blast propagation/collision.
    for (int y=0;y<mapLength;++y) for (int x=0;x<mapLength;++x) {
        const Rectangle dest={static_cast<float>(x*WORLD_TILE_SIZE),static_cast<float>(y*WORLD_TILE_SIZE),WORLD_TILE_SIZE,WORLD_TILE_SIZE};
        if (!CheckCollisionRecs(dest,visible)) continue;
        if (const auto frame=GetFlameFrame({x,y})) {
            const unsigned mask=GetFlameConnections({x,y});
            const bool origin=IsFlameCenter({x,y});
            const auto shape=origin?FlameShape::Center:SelectFlameShape(mask);
            const Texture2D sheet=flameSheets_[static_cast<int>(shape)];
            constexpr unsigned allDirections=(1u<<up)|(1u<<down)|(1u<<left)|(1u<<right);
            if (sheet.id && !origin && shape==FlameShape::Center && mask!=0 && mask!=allDirections) {
                // No corner/T artwork exists: retain the center plus only the
                // arms that connect to actual neighbouring fire cells. Full
                // crosses and isolated centers use the complete center sprite.
                const auto piece=[&](Rectangle part) {
                    const Rectangle source={*frame*16+part.x,part.y,part.width,part.height};
                    const Rectangle target={dest.x+part.x*scale,dest.y+part.y*scale,part.width*scale,part.height*scale};
                    DrawTexturePro(sheet,source,target,{0,0},0,WHITE);
                };
                piece({4,4,8,8});
                if (mask&(1u<<up)) piece({4,0,8,4});
                if (mask&(1u<<down)) piece({4,12,8,4});
                if (mask&(1u<<left)) piece({0,4,4,8});
                if (mask&(1u<<right)) piece({12,4,4,8});
            } else if (sheet.id) DrawTexturePro(sheet,{static_cast<float>(*frame*16),0,16,16},dest,{0,0},0,WHITE);
        }
        // Overlay fragments on top of fire while the base map already shows the
        // C-provided floor. Ending this animation never mutates authoritative tiles.
        if (const auto frame=GetCrateBreakFrame({x,y}); frame && crateBreakSheet_.id)
            DrawTexturePro(crateBreakSheet_,{static_cast<float>(*frame*16),0,16,16},dest,{0,0},0,WHITE);
    }
    std::array<int, ROOM_MAX_PLAYERS> order{};
    std::array<std::optional<Vector2>, ROOM_MAX_PLAYERS> renderedPositions{};
    for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) {
        order[p]=p; renderedPositions[p]=GetRenderedPosition(p);
        if(!renderedPositions[p]) if(const auto death=GetDeathRender(p)) renderedPositions[p]=death->position;
    }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return renderedPositions[a].value_or(Vector2{-1, -1}).y < renderedPositions[b].value_or(Vector2{-1, -1}).y;
    });
    for (int p : order) {
        if (!IsPlayerVisible(p)) continue;
        if (!renderedPositions[p]) continue;
        const auto dying=GetDeathRender(p);
        if(dying && dying->alpha==0) continue;
        const auto sprite=dying ? deaths_[p].sprite : SamplePlayerSprite(p);
        const Texture2D texture=sprite.texture;
        const Rectangle source=sprite.source;
        const double now=GetTime();
        if(!texture.id) continue;
        const float w = std::abs(source.width) * scale, h = source.height * scale;
        const Vector2 rendered = *renderedPositions[p];
        const Rectangle dest = {std::round(rendered.x * WORLD_TILE_SIZE + (WORLD_TILE_SIZE - w) / 2),
                                std::round((rendered.y + 1) * WORLD_TILE_SIZE - h), w, h};
        if (CheckCollisionRecs(dest, visible)) {
            if(dying && dying->silhouette) BeginShaderMode(deathShader_);
            DrawTexturePro(texture,source,dest,{0,0},0,Color{255,255,255,dying?dying->alpha:static_cast<unsigned char>(255)});
            if(dying && dying->silhouette) EndShaderMode();
        }
        if (!dying && state_.players[p].dizzy && decoration != decorations.end()) {
            // 24x12 overlay above the head/upper body; never crop the 24x24 character.
            const Rectangle stars = {dest.x, dest.y + 8, 24 * scale, 12 * scale};
            if (CheckCollisionRecs(stars, visible))
                DrawTexturePro(decoration->second.textures[0],
                    {static_cast<float>(DizzyFrame(now) * 24), 0, 24, 12}, stars, {0, 0}, 0, WHITE);
        }
    }
    // Contact sparks sit above players at the C-provided contact tile. They are
    // separate from the looping dizzy_stars effect and never follow recoil positions.
    if (collisionSparkSheet_.id) for (int y=0;y<mapLength;++y) for(int x=0;x<mapLength;++x) {
        if (const auto frame=GetCollisionSparkFrame({x,y})) {
            const Rectangle dest={static_cast<float>(x*WORLD_TILE_SIZE),static_cast<float>(y*WORLD_TILE_SIZE),WORLD_TILE_SIZE,WORLD_TILE_SIZE};
            if (CheckCollisionRecs(dest,visible))
                DrawTexturePro(collisionSparkSheet_,{static_cast<float>(*frame*16),0,16,16},dest,{0,0},0,WHITE);
        }
    }
    EndMode2D();
    EndScissorMode();
    if (minimapVisible_) {
        DrawTextEx(font_, "MAP / M", {800, 40}, 12, 2, UIColors::SecondaryText);
        DrawRectangleRec({800, 64, 144, 144}, UIColors::Text);
        DrawRectangleRec({803, 67, 138, 138}, UIColors::Panel);
        const auto mini = GetMinimapMapRect();
        const float cell = mini.width / mapLength;
        for (int y = 0; y < mapLength; ++y) for (int x = 0; x < mapLength; ++x) {
            const auto tile = map[x][y];
            const Color color = tile == wall ? UIColors::MinimapWall :
                                tile == weakwall ? UIColors::MinimapBox : UIColors::MinimapGrass;
            DrawRectangleRec({mini.x + x * cell, mini.y + y * cell, cell, cell}, color);
        }
        auto viewBox = GetMinimapViewportRect();
        viewBox.x = std::round(viewBox.x); viewBox.y = std::round(viewBox.y);
        viewBox.width = std::round(viewBox.width); viewBox.height = std::round(viewBox.height);
        DrawRectangleLinesEx(viewBox, 1, UIColors::Text);
        for (const auto& bombPosition : GetMinimapBombPositions())
            DrawCircleV(bombPosition, 2, UIColors::Text);
        constexpr std::array<Color, ROOM_CHARACTER_COUNT> colors = {
            UIColors::Coral, UIColors::Honey, UIColors::Sage, UIColors::Mist};
        const auto marker = [&](int p) {
            const int character = state_.players[p].characterId;
            if (character < 0 || character >= ROOM_CHARACTER_COUNT) return;
            if (const auto pos = GetMinimapPlayerPosition(p)) {
                const float x = std::round(pos->x), y = std::round(pos->y);
                if (p == state_.localSlot)
                    DrawRectangleRec({x-4,y-4,9,9}, UIColors::LocalPlayer);
                DrawRectangleRec({x-3,y-3,7,7}, UIColors::Text);
                DrawRectangleRec({x-2,y-2,5,5}, colors[character]);
            }
        };
        for (int p=0; p<ROOM_MAX_PLAYERS; ++p) if (p!=state_.localSlot) marker(p);
        if (state_.localSlot>=0 && state_.localSlot<ROOM_MAX_PLAYERS) marker(state_.localSlot);
    }
    centeredLabel(status, 692, statusColor);
    if (LocalPlayerDead(state_)) {
        const bool choosing = watched < 0;
        const bool showDeathOverlay=choosing && !GetDeathRender(state_.localSlot);
        if (showDeathOverlay) {
            DrawRectangle(0, 0, 960, 720, deathShade);
            const auto message = [&](const char* text, float y, float size) {
                const auto measured = MeasureTextEx(font_, text, size, 2);
                DrawTextEx(font_, text, {std::round((960 - measured.x) / 2), y}, size, 2, UIColors::Background);
            };
            message("DEAD", 312, 48);
            bool any = false;
            for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) any = any || CanSpectate(state_, p);
            message(any ? "CHOOSE A PLAYER TO SPECTATE" : "NO PLAYERS TO SPECTATE", 380, 16);
        }
        // Render the selector AFTER the mask so the controls stay readable/clickable.
        DrawTextEx(font_, "SPECTATE", {800, 232}, 16, 2,
                   showDeathOverlay ? UIColors::Background : UIColors::Text);
        DrawTextEx(font_, "CLICK / 1-4", {800, 252}, 12, 2,
                   showDeathOverlay ? UIColors::Background : UIColors::SecondaryText);
        if (decoration != decorations.end()) {
            for (int p = 0; p < ROOM_MAX_PLAYERS; ++p) if (CanSpectate(state_, p)) {
                if (p == watched) {
                    const auto b = SpectatorButtonBounds(p);
                    DrawRectangleRec({b.x - 3, b.y - 3, b.width + 6, b.height + 6}, UIColors::LocalPlayer);
                }
                decoration->second.spectatorButtons[p]->Draw();
            }
            if (!choosing) decoration->second.deathScreenButton->Draw();
        }
    }
}
