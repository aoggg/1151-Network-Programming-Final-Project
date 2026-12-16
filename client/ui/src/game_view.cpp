#include "game_view.hpp"
#include "ui_color.hpp"
#include "button.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <memory>
#include <cstdio>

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
    std::array<Texture2D,ROOM_CHARACTER_COUNT> skills{};
    Texture2D portal{}, transfer{};
    Texture2D chaosStars{};
};
std::unordered_map<const GameView*, DecorationTextures> decorations;
struct SpectatorView {
    int selected = -1;
    std::optional<Vector2> lastFocus;
};
std::unordered_map<const GameView*, SpectatorView> spectators;
constexpr Color deathShade = {75, 82, 96, 128}; // #4B5260, 50% alpha.
Rectangle SpectatorButtonBounds(int slot) { return {752, 410.0f + slot * 44, 180, 40}; }
bool LocalPlayerDead(const GameViewState& state) {
    return state.localSlot >= 0 && state.localSlot < ROOM_MAX_PLAYERS && state.players[state.localSlot].dead &&
           (state.phase == Game_Start || state.phase == Game_End_Countdown || state.phase == Game_End);
}
bool CanSpectate(const GameViewState& state, int slot) {
    if (slot < 0 || slot >= ROOM_MAX_PLAYERS || slot == state.localSlot) return false;
    const auto& p = state.players[slot];
    const bool visibleWhileWatched = !p.isInvisible || p.characterId == static_cast<int>(CharacterId::Coral);
    return p.canSpectate && visibleWhileWatched && p.occupied && !p.dead && p.position && p.position->x >= 0 && p.position->y >= 0 &&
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
        Rectangle{752, 610, 180, 40}, "DEAD SCREEN", decoration.buttonFont, 16, UIColors::Text);
    for(int c=0;c<ROOM_CHARACTER_COUNT;++c) {
        const auto path=std::string("client/assets/skill/")+roles[c]+".png";
        auto& icon=decoration.skills[c];
        if(FileExists(path.c_str())) icon=LoadTexture(path.c_str());
        if(icon.id && (icon.width!=16 || icon.height!=16)) {UnloadTexture(icon);icon={};}
        if(icon.id) SetTextureFilter(icon,TEXTURE_FILTER_POINT);
        else TraceLog(LOG_WARNING,"Missing 16x16 skill icon: %s",path.c_str());
    }
    decoration.portal=LoadTexture("client/assets/portal.png");
    decoration.transfer=LoadTexture("client/assets/transfer.png");
    for(auto* t:{&decoration.portal,&decoration.transfer}) if(t->id) SetTextureFilter(*t,TEXTURE_FILTER_POINT);
    if(decoration.portal.id && (decoration.portal.width!=48 || decoration.portal.height!=16)) {
        UnloadTexture(decoration.portal);decoration.portal={};
    }
    if(decoration.transfer.id && (decoration.transfer.width!=72 || decoration.transfer.height!=24)) {
        UnloadTexture(decoration.transfer);decoration.transfer={};
    }
    if(!decoration.portal.id || !decoration.transfer.id)
        TraceLog(LOG_WARNING,"Sage FX require portal.png (48x16) and transfer.png (72x24); missing FX use placeholders");
    decoration.chaosStars=LoadTexture("client/assets/chaos_stars.png");
    if(decoration.chaosStars.id && (decoration.chaosStars.width!=72 || decoration.chaosStars.height!=24)) {
        UnloadTexture(decoration.chaosStars);decoration.chaosStars={};
    }
    if(decoration.chaosStars.id) SetTextureFilter(decoration.chaosStars,TEXTURE_FILTER_POINT);
    else TraceLog(LOG_WARNING,"Chaos overlay needs chaos_stars.png: three 24x24 frames");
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
        if(decoration->second.portal.id) UnloadTexture(decoration->second.portal);
        if(decoration->second.transfer.id) UnloadTexture(decoration->second.transfer);
        if(decoration->second.chaosStars.id) UnloadTexture(decoration->second.chaosStars);
        for(const auto& icon:decoration->second.skills) if(icon.id) UnloadTexture(icon);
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
    portalVisual_={};teleportVisuals_.clear();skillStarts_.clear();
    skillDeadline_.reset();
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
std::optional<int> GameView::GetChaosFrame(int player) const {
    if(!IsPlayerVisible(player) || !state_.players[player].chaosAffected ||
       state_.players[player].dead || !GetRenderedPosition(player)) return std::nullopt;
    return DizzyFrame(GetTime()); // three frames; ordinary snapshots never restart the loop
}
std::optional<int> GameView::GetPortalFrame() const {
    if(!portalVisual_.active) return std::nullopt;
    return static_cast<int>(std::max(0.0,GetTime()-portalVisual_.started)/PORTAL_FRAME_DURATION)%3;
}
std::optional<int> GameView::GetTeleportFrame(int player,bool arriving) const {
    if(!IsPlayerVisible(player)) return std::nullopt;
    for(auto it=teleportVisuals_.rbegin();it!=teleportVisuals_.rend();++it) {
        const double age=GetTime()-it->started;
        if(it->actor==player && it->arriving==arriving && age>=0 && age<TELEPORT_DURATION) {
            const int frame=std::min(2,static_cast<int>(age/TELEPORT_FRAME_DURATION));
            return arriving?2-frame:frame;
        }
    }
    return std::nullopt;
}
Color GameView::GetBackgroundColor() const {
    if(state_.localSlot<0 || state_.localSlot>=ROOM_MAX_PLAYERS) return UIColors::Background;
    // Keep the local character's theme even while spectating another player.
    switch(state_.players[state_.localSlot].characterId) {
        case static_cast<int>(CharacterId::Coral): return UIColors::CoralBackground;
        case static_cast<int>(CharacterId::Honey): return UIColors::HoneyBackground;
        case static_cast<int>(CharacterId::Sage): return UIColors::SageBackground;
        case static_cast<int>(CharacterId::Mist): return UIColors::MistBackground;
        default: return UIColors::Background;
    }
}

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
    bool hasSource=false;
    const double now=GetTime();
    for(const auto& source:flameSources_[tile.x][tile.y]) {
        const double age=now-source.started;
        if(age<0 || age>=FLAME_ANIMATION_DURATION) continue;
        hasSource=true;
        const auto& geometry=source.geometry;
        const auto connectsTo = [&](int dir, XY neighbour) {
            if(!ValidPosition(neighbour)) return false;
            if(geometry.connections & (1u<<dir)) return true; // may arrive in a later snapshot
            const auto& sources=flameSources_[neighbour.x][neighbour.y];
            return std::any_of(sources.begin(),sources.end(),[&](const FlameSource& other) {
                return other.geometry.explosion_id==geometry.explosion_id && other.started==source.started;
            });
        };
        if(tile.x==geometry.origin_x && tile.y==geometry.origin_y) {
            if(connectsTo(up,{tile.x,tile.y-1})) mask|=1u<<up;
            if(connectsTo(down,{tile.x,tile.y+1})) mask|=1u<<down;
            if(connectsTo(left,{tile.x-1,tile.y})) mask|=1u<<left;
            if(connectsTo(right,{tile.x+1,tile.y})) mask|=1u<<right;
        } else if(tile.y==geometry.origin_y) {
            const bool rightArm=tile.x>geometry.origin_x;
            mask|=1u<<(rightArm?left:right);
            const int outward=rightArm?right:left;
            if(connectsTo(outward,{tile.x+(rightArm?1:-1),tile.y})) mask|=1u<<outward;
        } else if(tile.x==geometry.origin_x) {
            const bool downArm=tile.y>geometry.origin_y;
            mask|=1u<<(downArm?up:down);
            const int outward=downArm?down:up;
            if(connectsTo(outward,{tile.x,tile.y+(downArm?1:-1)})) mask|=1u<<outward;
        }
    }
    if(hasSource) {
        // The protocol reports shared cells only once. Recover both connections
        // when this burning tile is strictly between another blast's origin and
        // one of its reported cells. Do not extend a ray beyond its reported hit.
        constexpr double chainArrivalWindow = 0.10;
        const auto& tileSources = flameSources_[tile.x][tile.y];
        const auto bridgesTile = [&](XY hit, bool horizontal, bool positive) {
            const int axis = horizontal ? tile.x : tile.y;
            const int line = horizontal ? tile.y : tile.x;
            for(const auto& source : flameSources_[hit.x][hit.y]) {
                const auto& geometry = source.geometry;
                const int originAxis = horizontal ? geometry.origin_x : geometry.origin_y;
                const int originLine = horizontal ? geometry.origin_y : geometry.origin_x;
                const double age = now - source.started;
                if(originLine != line || (positive ? originAxis >= axis : originAxis <= axis) ||
                   age < 0 || age >= FLAME_ANIMATION_DURATION) continue;
                if(std::any_of(tileSources.begin(),tileSources.end(),[&](const FlameSource& tileSource) {
                    const double tileAge = now - tileSource.started;
                    return tileAge >= 0 && tileAge < FLAME_ANIMATION_DURATION &&
                           std::abs(tileSource.started-source.started) <= chainArrivalWindow;
                })) return true;
            }
            return false;
        };
        const auto bridgesAxis = [&](bool horizontal) {
            const XY step = horizontal ? XY{1,0} : XY{0,1};
            for(int sign : {-1,1}) {
                XY hit = {tile.x+sign*step.x,tile.y+sign*step.y};
                while(ValidPosition(hit)) {
                    if(bridgesTile(hit,horizontal,sign>0)) return true;
                    hit.x += sign*step.x;
                    hit.y += sign*step.y;
                }
            }
            return false;
        };
        constexpr unsigned horizontal = (1u<<left)|(1u<<right);
        constexpr unsigned vertical = (1u<<up)|(1u<<down);
        if((mask&horizontal)!=horizontal && bridgesAxis(true)) mask|=horizontal;
        if((mask&vertical)!=vertical && bridgesAxis(false)) mask|=vertical;
        return mask;
    }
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
    const int slot = state.localSlot;
    if (slot >= 0 && slot < ROOM_MAX_PLAYERS) {
        const auto& player = state.players[slot];
        const auto& previous = state_.players[slot];
        const bool sameSkill = state.stageId == state_.stageId && slot == state_.localSlot &&
                               player.characterId == previous.characterId;
        const int status = player.combat.skill_status;
        const bool portalSet = player.characterId == static_cast<int>(CharacterId::Sage) &&
                               status == GUI_SKILL_PORTAL_SET;
        constexpr int seconds[] = {15, 0, 20, 25};
        const int role = player.characterId;
        if (role < 0 || role >= ROOM_CHARACTER_COUNT || seconds[role] == 0 ||
            (!portalSet && status != GUI_SKILL_COOLDOWN)) {
            skillDeadline_.reset();
        } else if (!sameSkill || !skillDeadline_ ||
                   (portalSet && previous.combat.skill_status != GUI_SKILL_PORTAL_SET)) {
            // Keep Sage's placement deadline through the transition to COOLDOWN.
            skillDeadline_ = GetTime() + seconds[role];
        }
    } else {
        skillDeadline_.reset();
    }
    const bool changedStage=!effectStageKnown_ || state.stageId!=effectStage_;
    if (changedStage) {
        portalVisual_={};teleportVisuals_.clear();skillStarts_.clear();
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
    const auto& portal=state.portal;
    if(portal.active && portal.owner_slot>=0 && portal.owner_slot<ROOM_MAX_PLAYERS && ValidPosition({portal.x,portal.y})) {
        if(!portalVisual_.active || state_.portal.owner_slot!=portal.owner_slot ||
           portalVisual_.position.x!=portal.x || portalVisual_.position.y!=portal.y)
            portalVisual_={true,{portal.x,portal.y},effectNow};
    } else portalVisual_={};
    teleportVisuals_.erase(std::remove_if(teleportVisuals_.begin(),teleportVisuals_.end(),[&](const TeleportVisual& v){
        return effectNow-v.started>=TELEPORT_DURATION;
    }),teleportVisuals_.end());
    for(auto i=skillStarts_.begin();i!=skillStarts_.end();)
        if(effectNow-i->second>=TELEPORT_DURATION) i=skillStarts_.erase(i); else ++i;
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
                    const auto [startIt, firstTile]=explosionStarts_.emplace(event.explosion.explosion_id,effectNow);
                    const double start=startIt->second;
                    const XY origin={event.explosion.origin_x,event.explosion.origin_y};
                    if(firstTile && ValidPosition(origin) && (origin.x!=event.x || origin.y!=event.y)) {
                        // The bomb center is confirmed even if its tile was sent under an earlier blast.
                        auto center=event.explosion;
                        center.connections=0;
                        center.is_center=1;
                        flameSources_[origin.x][origin.y].push_back({center,start});
                    }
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
            else if((event.type==GUI_EFFECT_TELEPORT_DEPART || event.type==GUI_EFFECT_TELEPORT_ARRIVE) && event.skill_action_id) {
                const double start=skillStarts_.emplace(event.skill_action_id,effectNow).first->second;
                teleportVisuals_.push_back({event.source_slot,event.type==GUI_EFFECT_TELEPORT_ARRIVE,{event.x,event.y},start});
            }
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
    return FitMinimap({mapLength, mapLength}, {748, 140, 184, 184});
}

Vector2 GameView::ProjectMinimapTile(Vector2 tile) const {
    const auto mini = GetMinimapMapRect();
    return {mini.x + (tile.x + 0.5f) / mapLength * mini.width,
            mini.y + (tile.y + 0.5f) / mapLength * mini.height};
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
        (player == state_.localSlot || !state_.players[player].isInvisible ||
         player == SpectatedSlot(this, state_));
}
unsigned char GameView::GetPlayerOpacity(int player) const {
    if(!IsPlayerVisible(player)) return 0;
    return state_.players[player].isInvisible ? 128 : 255;
}

std::optional<Vector2> GameView::GetMinimapPlayerPosition(int player) const {
    if (!IsPlayerVisible(player)) return std::nullopt;
    if (state_.players[player].dead || (player != state_.localSlot && state_.players[player].isInvisible))
        return std::nullopt;
    const auto local = GetRenderedPosition(player);
    if (!local) return std::nullopt;
    return ProjectMinimapTile(*local);
}

std::optional<Vector2> GameView::GetMinimapPortalPosition() const {
    const auto& portal = state_.portal;
    const int local = state_.localSlot;
    if (!portal.active || local < 0 || local >= ROOM_MAX_PLAYERS || portal.owner_slot != local ||
        state_.players[local].characterId != static_cast<int>(CharacterId::Sage) ||
        !ValidPosition({portal.x, portal.y})) return std::nullopt;
    return ProjectMinimapTile({float(portal.x), float(portal.y)});
}

std::vector<Vector2> GameView::GetMinimapBombPositions() const {
    std::vector<Vector2> markers;
    const auto visible = GetVisibleWorldRect();
    for (const auto& b : state_.bombs) {
        if (b.x < 0 || b.y < 0 || b.x >= mapLength || b.y >= mapLength) continue;
        // Match the tile sprite's intersection with the current camera viewport.
        const Rectangle tile = {float(b.x * WORLD_TILE_SIZE), float(b.y * WORLD_TILE_SIZE), WORLD_TILE_SIZE, WORLD_TILE_SIZE};
        if (CheckCollisionRecs(tile, visible)) {
            const auto center = ProjectMinimapTile({float(b.x), float(b.y)});
            markers.push_back({std::round(center.x), std::round(center.y)});
        }
    }
    return markers;
}

bool GameView::IsMinimapVisible() const { return minimapVisible_; }

std::optional<int> GameView::GetSkillCooldownSeconds() const {
    if(!skillDeadline_) return std::nullopt;
    return static_cast<int>(std::ceil(std::max(0.0,*skillDeadline_-GetTime())));
}
bool GameView::IsSkillShaded() const {
    if(state_.localSlot<0 || state_.localSlot>=ROOM_MAX_PLAYERS) return true;
    const int status=state_.players[state_.localSlot].combat.skill_status;
    return status==GUI_SKILL_UNKNOWN || status==GUI_SKILL_ACTIVE ||
           status==GUI_SKILL_COOLDOWN || status==GUI_SKILL_UNAVAILABLE;
}
void GameView::DrawSidebar() const {
    constexpr Color muted={99,119,122,255}, shade={99,119,122,115}; // #63777A at 45%
    const auto text=[&](const char* s,float x,float y,float size=24,Color color=UIColors::Text) {
        DrawTextEx(font_,s,{std::round(x),std::round(y)},size,0,color);
    };
    // Small pixel cuts preserve the GUI style while following the reference layout.
    DrawRectangleRec({730,48,220,624},UIColors::Text);
    DrawRectangleRec({728,50,224,620},UIColors::Text);
    DrawRectangleRec({730,50,220,620},UIColors::Background);
    char value[48];
    const int local=state_.localSlot;
    const auto* player=local>=0 && local<ROOM_MAX_PLAYERS?&state_.players[local]:nullptr;
    const int role=player?player->characterId:-1;
    const bool known=role>=0 && role<ROOM_CHARACTER_COUNT;
    constexpr Color accents[]={UIColors::Coral,UIColors::Honey,UIColors::Sage,UIColors::Mist};
    constexpr Color backgrounds[]={UIColors::CoralBackground,UIColors::HoneyBackground,UIColors::SageBackground,UIColors::MistBackground};
    const Color accent=known?accents[role]:muted;
    const Color iconBackground=known?backgrounds[role]:UIColors::Panel;
    DrawRectangleRec({730,50,220,44},known?iconBackground:UIColors::Background);
    DrawRectangleRec({740,96,200,2},accent);
    text("PLAYER STATUS",740,60);
    std::snprintf(value,sizeof value,"P%s",player?std::to_string(local).c_str():"?");
    text(value,914,60,24,muted);
    text("MINIMAP / M",740,110,24,muted);
    DrawRectangleRec({740,132,200,200},UIColors::Text);
    DrawRectangleRec({742,134,196,196},UIColors::Panel);
    if(!minimapVisible_) text("MAP HIDDEN",774,224,24,muted);
    DrawRectangleRec({740,348,200,2},UIColors::Empty);
    if(LocalPlayerDead(state_)) return; // lower area is reserved for spectator controls
    text("SKILL",740,364,24,muted);
    constexpr const char* names[]={"INVISIBILITY","EXTRA LIFE","PORTAL","CONTROL"};
    const Rectangle icon={740,396,64,64};
    DrawRectangleRec({738,394,68,68},accent);
    DrawRectangleRec(icon,iconBackground);
    const auto decoration=decorations.find(this);
    if(known && decoration!=decorations.end() && decoration->second.skills[role].id)
        DrawTexturePro(decoration->second.skills[role],{0,0,16,16},icon,{0,0},0,WHITE);
    else text("?",762,416,24,muted);
    if(IsSkillShaded()) DrawRectangleRec(icon,shade);
    if(const auto remaining=GetSkillCooldownSeconds()) {
        const auto label=std::to_string(*remaining);
        const auto m=MeasureTextEx(font_,label.c_str(),36,0);
        const Vector2 pos={std::round(icon.x+(icon.width-m.x)/2),std::round(icon.y+(icon.height-m.y)/2)};
        DrawTextEx(font_,label.c_str(),{pos.x+1,pos.y+1},36,0,UIColors::Text);
        DrawTextEx(font_,label.c_str(),pos,36,0,{255,249,233,255});
    }
    text(known?names[role]:"UNKNOWN",816,396);
    if(role==static_cast<int>(CharacterId::Mist)) text("CHAOS",816,420);
    const auto combat=player?player->combat:GuiPlayerCombatSnapshot{};
    const char* status="NO DATA";
    switch(combat.skill_status) {
        case GUI_SKILL_READY: status="READY"; break;
        case GUI_SKILL_COOLDOWN: status="COOLDOWN"; break;
        case GUI_SKILL_ACTIVE: status="IN USE"; break;
        case GUI_SKILL_PORTAL_SET: status="PORTAL SET"; break;
        case GUI_SKILL_PASSIVE: status="PASSIVE"; break;
        case GUI_SKILL_UNAVAILABLE: status=role==1?"USED":"LOCKED"; break;
    }
    text(status,816,448,24,muted);
    if(known && role!=static_cast<int>(CharacterId::Honey)) text("Q",740,476,12,muted);
    DrawRectangleRec({740,500,200,2},UIColors::Empty);
    const auto& hud = state_.localHud;
    text("BOMBS",740,516,24,muted);
    DrawRectangleRec({738,550,68,68},accent);
    DrawRectangleRec({740,552,64,64},iconBackground);
    if(decoration!=decorations.end()) DrawTexturePro(decoration->second.textures[1],{0,0,16,16},
        {756,568,32,32},{0,0},0,hud.bomb_count_known && hud.bomb_available==0?Color{150,160,160,255}:WHITE);
    if(hud.bomb_count_known) std::snprintf(value,sizeof value,"%d",hud.bomb_available);
    else std::snprintf(value,sizeof value,"--");
    text(value,816,546,48,hud.bomb_count_known && hud.bomb_available==0?muted:UIColors::Text);
    if(hud.bomb_count_known) std::snprintf(value,sizeof value,"/ %d",hud.bomb_capacity);
    else std::snprintf(value,sizeof value,"/ --");
    text(value,876,570,24,muted);
    text("SPACE",816,626,24,muted);
}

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
        if(const auto frame=GetPortalFrame()) {
            const auto p=portalVisual_.position;
            const Rectangle dest={float(p.x*WORLD_TILE_SIZE),float(p.y*WORLD_TILE_SIZE),WORLD_TILE_SIZE,WORLD_TILE_SIZE};
            if(CheckCollisionRecs(dest,visible)) {
                if(decoration->second.portal.id)
                    DrawTexturePro(decoration->second.portal,{float(*frame*16),0,16,16},dest,{0,0},0,WHITE);
                else {DrawRectangleLinesEx(dest,2,UIColors::Mist);DrawTextEx(font_,"NO FX",{dest.x,dest.y},12,0,UIColors::Text);}
            }
        }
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
            const auto alpha=static_cast<unsigned char>(GetPlayerOpacity(p)*(dying?dying->alpha:255)/255);
            DrawTexturePro(texture,source,dest,{0,0},0,Color{255,255,255,alpha});
            if(dying && dying->silhouette) EndShaderMode();
        }
        if (!dying && state_.players[p].dizzy && decoration != decorations.end()) {
            // 24x12 overlay above the head/upper body; never crop the 24x24 character.
            const Rectangle stars = {dest.x, dest.y + 8, 24 * scale, 12 * scale};
            if (CheckCollisionRecs(stars, visible))
                DrawTexturePro(decoration->second.textures[0],
                    {static_cast<float>(DizzyFrame(now) * 24), 0, 24, 12}, stars, {0, 0}, 0, Color{255,255,255,GetPlayerOpacity(p)});
        }
        if(!dying && decoration!=decorations.end() && decoration->second.chaosStars.id) {
            if(const auto frame=GetChaosFrame(p)) {
                // The new full-frame artwork already places chaos stars below the
                // head. Align its transparent 24x24 canvas with the character.
                const Rectangle stars={dest.x,dest.y,24*scale,24*scale};
                if(CheckCollisionRecs(stars,visible)) DrawTexturePro(decoration->second.chaosStars,
                    {float(*frame*24),0,24,24},stars,{0,0},0,Color{255,255,255,GetPlayerOpacity(p)});
            }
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
    // Endpoint FX are cosmetic only. The actor/camera already use the C-provided
    // snapped destination; animation never delays input or changes position.
    for(const auto& fx:teleportVisuals_) {
        const double age=GetTime()-fx.started;
        if(age<0 || age>=TELEPORT_DURATION || !IsPlayerVisible(fx.actor)) continue;
        const int phase=std::min(2,static_cast<int>(age/TELEPORT_FRAME_DURATION));
        const int frame=fx.arriving?2-phase:phase;
        const Rectangle dest={float(fx.position.x*WORLD_TILE_SIZE-16),float(fx.position.y*WORLD_TILE_SIZE-32),96,96};
        if(!CheckCollisionRecs(dest,visible)) continue;
        if(decoration!=decorations.end() && decoration->second.transfer.id)
            DrawTexturePro(decoration->second.transfer,{float(frame*24),0,24,24},dest,{0,0},0,WHITE);
        else {DrawRectangleLinesEx(dest,2,UIColors::Mist);DrawTextEx(font_,"NO FX",{dest.x,dest.y},12,0,UIColors::Text);}
    }
    EndMode2D();
    EndScissorMode();
    DrawSidebar();
    if (minimapVisible_) {
        const auto mini = GetMinimapMapRect();
        const float cell = mini.width / mapLength;
        for (int y = 0; y < mapLength; ++y) for (int x = 0; x < mapLength; ++x) {
            const auto tile = map[x][y];
            const Color color = tile == wall ? UIColors::MinimapWall :
                                tile == weakwall ? UIColors::MinimapBox : UIColors::MinimapGrass;
            DrawRectangleRec({mini.x + x * cell, mini.y + y * cell,cell,cell},color);
        }
        auto viewBox = GetMinimapViewportRect();
        viewBox.x = std::round(viewBox.x); viewBox.y = std::round(viewBox.y);
        viewBox.width = std::round(viewBox.width); viewBox.height = std::round(viewBox.height);
        // Quiet corner brackets leave terrain and markers unobstructed.
        if(viewBox.width>0 && viewBox.height>0) {
            const float arm=std::min({8.0f,std::floor(viewBox.width/2),std::floor(viewBox.height/2)});
            if(arm>=1) for(int cy=0;cy<2;++cy) for(int cx=0;cx<2;++cx) {
                const float x=viewBox.x+(cx?viewBox.width-1:0);
                const float y=viewBox.y+(cy?viewBox.height-1:0);
                DrawRectangleRec({cx?x-arm+1:x,y,arm,1},UIColors::Background);
                DrawRectangleRec({x,cy?y-arm+1:y,1,arm},UIColors::Background);
            }
        }
        if (const auto portal = GetMinimapPortalPosition()) {
            // Palette indices for a hollow, 7x7 pixel ring. Dots leave terrain visible.
            constexpr const char* ring[] = {
                "..000..",
                ".03210.",
                "02...10",
                "01...10",
                "01...20",
                ".01120.",
                "..000..",
            };
            constexpr Color palette[] = {
                {70,88,108,255}, {133,125,184,255}, {193,182,227,255}, {231,222,248,255},
            };
            const int left = static_cast<int>(std::round(portal->x)) - 3;
            const int top = static_cast<int>(std::round(portal->y)) - 3;
            for (int y = 0; y < 7; ++y) for (int x = 0; x < 7; ++x) {
                const char pixel = ring[y][x];
                if (pixel != '.') DrawPixel(left + x, top + y, palette[pixel - '0']);
            }
        }
        for (const auto& bombPosition : GetMinimapBombPositions())
            DrawCircleV(bombPosition, 2, UIColors::Text);
        constexpr std::array<Color, ROOM_CHARACTER_COUNT> colors = {
            UIColors::Coral, UIColors::Honey, UIColors::Sage, UIColors::Mist};
        const auto marker = [&](int p) {
            const int character = state_.players[p].characterId;
            if (character < 0 || character >= ROOM_CHARACTER_COUNT) return;
            if (const auto pos = GetMinimapPlayerPosition(p)) {
                const float x = std::round(pos->x), y = std::round(pos->y);
                const float half=p==state_.localSlot?3:2;
                DrawRectangleRec({x-half-1,y-half-1,half*2+3,half*2+3},UIColors::Text);
                DrawRectangleRec({x-half,y-half,half*2+1,half*2+1},colors[character]);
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
        DrawTextEx(font_, "SPECTATE", {740, 364}, 24, 2,
                   showDeathOverlay ? UIColors::Background : UIColors::Text);
        DrawTextEx(font_, "CLICK / 1-4", {740, 388}, 12, 2,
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
