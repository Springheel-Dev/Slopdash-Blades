// The NXE home page as data: its channels, their slots, each slot's scene and
// its A action. 9199 calls the system "epix" (epix://xbox360channel.xml); its
// channels come from the homepage package's emb_homepage.xml and the channel
// files that names (xbox360channel.xml, welcome.xml, communitychannel.xml),
// read from the user's nxe.pak at run time (nxe_epix.h). Nothing here is
// taken from the files: these are the shapes 9199's own parser fills and the
// names its code knows, each cited by address in the user's 2.0.9199 dash.xex
// (load address 92000000), read 2026-11-04 with the XDK's dumpbin /disasm.
//
// The parsers are SAX handlers on element close (the element's name at +41Ch
// of the parser, its text at +43Ch; names compared without case, 9214C3B0):
//   - the home page:     922DBB88 (state at +1450h);
//   - a channel's
//     definition:        922DAEF0 (state at +1458h: 0 before <channeldef>,
//                        1 in it, 2 in <epixapp>, 3 in <slot>, 4 in
//                        <figurehead>, 5 in <epix>, 6 in <onclick>, 7 failed,
//                        8 done).
// An <action>, <format> or <tracking> the lookup tables below don't know fails
// the whole channel definition (state 7); a <button> or <postaction> they
// don't know is ignored, and a <reflection> is stored as -1.
//
// Used by the epix manager (nxe_epix.h) and by the channel strip and the slot
// scenes, which show it.
#pragma once

#include <string>
#include <vector>

namespace nxe {

// --- Lookup tables in 9199's code --------------------------------------------
// Each is { name, value } pairs, searched in order (922D9CB8: no match is -1).

// <format> of an <epix> object: the table at 927F2778 (10 entries).
enum EpixFormat {
    kFormatUnknown = -1,
    kFormatEmpty = 0,                   // "" (the table's first entry)
    kFormatEpixScene = 1,               // "EpixScene": <path> names a scene id (EpixSceneId)
    kFormatXzp = 2,                     // "XZP"
    kFormatScriptXzp = 3,               // "SCRIPTXZP"
    kFormatLuaXzp = 4,                  // "LUAXZP"
    kFormatSwf = 5,                     // "SWF"
    kFormatImg = 6,                     // "IMG"
    kFormatVideo = 7,                   // "VIDEO"
    kFormatBde = 8,                     // "BDE"
    kFormatPrimetime = 9,               // "PRIMETIME"
};

// <action> of an <onclick>: the table at 927F27C8 (4 entries; "" is -1, which
// fails the channel).
enum EpixAction {
    kActionUnknown = -1,
    kActionNone = 0,                    // "None"
    kActionEpixCmd = 1,                 // "EpixCmd": run <cmd> (EpixCommand)
    kActionKeyDown = 2,                 // "KeyDown": the slot's own scene takes the key
};

// <tracking> of a slot: the table at 927F27F8 (5 entries). A slot starts at 4.
enum EpixTracking {
    kTrackingUnknown = -1,
    kTrackingEmpty = 0,                 // ""
    kTrackingNone = 1,                  // "none"
    kTrackingClick = 2,                 // "click"
    kTrackingImpression = 3,            // "impression"
    kTrackingAll = 4,                   // "all"
};

// <button> and <postaction> of an <onclick>: the table at 927F2728 (10
// entries), the XDK's VK_PAD_ codes.
struct EpixButtonName { const char* name; unsigned vk; };
static const EpixButtonName kEpixButtons[] = {
    { "A", 0x5800 }, { "B", 0x5801 }, { "X", 0x5802 }, { "Y", 0x5803 },
    { "Start", 0x5814 }, { "Back", 0x5815 },
    { "RS", 0x5804 }, { "LS", 0x5805 },     // the shoulders (VK_PAD_RSHOULDER / LSHOULDER)
    { "RT", 0x5807 }, { "LT", 0x5806 },     // the triggers
};

// <cmd> of an EpixCmd: the table at 920288A0 (37 entries). 922D3738 looks it
// up; EcNavToRobo (14) goes to 922C5D50 with param1 and param2, every other
// command to 922D30C8, a switch on the number (its jump table at 92028AD0;
// each command's code address is given).
enum EpixCommand {
    kCmdUnknown = -1,
    kCmdCreateGamerProfile = 0,         // EcCreateGamerProfile           922D312C
    kCmdNavMarketplaceHome = 1,         // EcNavMarketplaceHome           922D3168
    kCmdNavToBDE = 2,                   // EcNavToBDE                     922D3184
    kCmdNavToGamesLibrary = 3,          // EcNavToGamesLibrary            922D31B4 (922C5580)
    kCmdNavToSettings = 4,              // EcNavToSettings                922D31D8
    kCmdNavToVideoLibrary = 5,          // EcNavToVideoLibrary            922D3204
    kCmdNavToStorageUpsell = 6,         // EcNavToStorageUpsell           922D3244
    kCmdNavToXboxBasics = 7,            // EcNavToXboxBasics              922D325C
    kCmdNavToWhatsNew = 8,              // EcNavToWhatsNew                922D326C
    kCmdShowGamerCard = 9,              // EcShowGamerCard                922D327C
    kCmdPlayVideo = 10,                 // EcPlayVideo                    922D328C
    kCmdPlayMigrationVideo = 11,        // EcPlayMigrationVideo           922D32A8
    kCmdLaunchFromSystemPackage = 12,   // EcLaunchFromSystemPackage      922D32B8
    kCmdNavToEpixManifest = 13,         // EcNavToEpixManifest            922D32F4
    kCmdNavToRobo = 14,                 // EcNavToRobo                    922C5D50
    kCmdNavToDashApp = 15,              // EcNavToDashApp                 922D3314
    kCmdNavToMediaCenter = 16,          // EcNavToMediaCenter             922D3330
    kCmdNavToMediaRoom = 17,            // EcNavToMediaRoom               922D3350
    kCmdLaunchNewImage = 18,            // EcLaunchNewImage               922D3368
    kCmdNavMarketplaceScriptAction = 19,      // EcNavMarketplaceScriptAction     922D3374
    kCmdNavMarketplaceScriptActionSafe = 20,  // EcNavMarketplaceScriptActionSafe 922D33A8
    kCmdAddFriend = 21,                 // EcAddFriend                    922D3458
    kCmdNavToLiveUpsell = 22,           // EcNavToLiveUpsell              922D349C
    kCmdNavToMusicLibrary = 23,         // EcNavToMusicLibrary            922D3218
    kCmdNavToPictureLibrary = 24,       // EcNavToPictureLibrary          922D3230
    kCmdNavToPicture = 25,              // EcNavToPicture                 922D34B0
    kCmdHideWelcomeChannel = 26,        // EcHideWelcomeChannel           922D34C0
    kCmdNavToOscar = 27,                // EcNavToOscar                   922D33DC
    kCmdNavChannelAsRome = 28,          // EcNavChannelAsRome             (922D3724: does nothing here)
    kCmdGoldUpgrade = 29,               // EcGoldUpgrade                  922D3544
    kCmdNavBack = 30,                   // EcNavBack                      922D3584
    kCmdNavToPurchaseSubscription = 31, // EcNavToPurchaseSubscription    922D35AC
    kCmdNavToPurchasePoints = 32,       // EcNavToPurchasePoints          922D365C
    kCmdNavToSolutions = 33,            // EcNavToSolutions               922D31EC
    kCmdNavToLocalEpixManifest = 34,    // EcNavToLocalEpixManifest       922D3300
    kCmdPlayLocalVideo = 35,            // EcPlayLocalVideo               922D36F4
    kCmdLaunchLocalTitle = 36,          // EcLaunchLocalTitle             922D370C
    kCmdCount = 37
};
static const char* const kEpixCommandNames[kCmdCount] = {
    "EcCreateGamerProfile", "EcNavMarketplaceHome", "EcNavToBDE", "EcNavToGamesLibrary",
    "EcNavToSettings", "EcNavToVideoLibrary", "EcNavToStorageUpsell", "EcNavToXboxBasics",
    "EcNavToWhatsNew", "EcShowGamerCard", "EcPlayVideo", "EcPlayMigrationVideo",
    "EcLaunchFromSystemPackage", "EcNavToEpixManifest", "EcNavToRobo", "EcNavToDashApp",
    "EcNavToMediaCenter", "EcNavToMediaRoom", "EcLaunchNewImage", "EcNavMarketplaceScriptAction",
    "EcNavMarketplaceScriptActionSafe", "EcAddFriend", "EcNavToLiveUpsell", "EcNavToMusicLibrary",
    "EcNavToPictureLibrary", "EcNavToPicture", "EcHideWelcomeChannel", "EcNavToOscar",
    "EcNavChannelAsRome", "EcGoldUpgrade", "EcNavBack", "EcNavToPurchaseSubscription",
    "EcNavToPurchasePoints", "EcNavToSolutions", "EcNavToLocalEpixManifest", "EcPlayLocalVideo",
    "EcLaunchLocalTitle",
};

// <path> of an EpixScene object: the table at 920289C8 (29 entries).
enum EpixSceneId {
    kSceneUnknown = -1,
    kSceneAchievements = 0, kSceneActiveDownloads, kSceneDvdTray, kSceneGameLibrary,
    kSceneGamerCard, kSceneHdDvdTray, kSceneNewArrivals, kScenePlayedGames, kSceneSpotlight,
    kSceneVideoLibrary, kSceneTempDetails, kSceneMediaCenter, kSceneMediaRoom, kSceneSettings,
    kSceneSolutions, kSceneAdvert, kSceneScriptSlot, kSceneMusicLibrary, kScenePictureLibrary,
    kSceneWhatsHot, kSceneXboxBasics, kSceneStorageUpsell, kSceneNxeVideo, kSceneHideWelcome,
    kSceneOfflinePromotions, kSceneOfflineVideo, kSceneOfflineFriends, kSceneOfflineGames,
    kSceneOfflineInsideXbox,
    kSceneCount = 29
};
static const char* const kEpixSceneNames[kSceneCount] = {
    "EsAchievements", "EsActiveDownloads", "EsDvdTray", "EsGameLibrary", "EsGamerCard",
    "EsHdDvdTray", "EsNewArrivals", "EsPlayedGames", "EsSpotlight", "EsVideoLibrary",
    "EsTempDetails", "EsMediaCenter", "EsMediaRoom", "EsSettings", "EsSolutions", "EsAdvert",
    "EsScriptSlot", "EsMusicLibrary", "EsPictureLibrary", "EsWhatsHot", "EsXboxBasics",
    "EsStorageUpsell", "EsNxeVideo", "EsHideWelcome", "EsOfflinePromotions", "EsOfflineVideo",
    "EsOfflineFriends", "EsOfflineGames", "EsOfflineInsideXbox",
};

// The scene file each scene id loads: 922D29F0, a switch on the id (its jump
// table at 92028AB0). The package is a module's resource, named as 921F4EB0
// names it (up to its "." or 8 characters: "slots.xzp" is resource "slots",
// "FirstRun.xzp" is "firstrun"); in nxe.pak, "dash/<package>". extslots is
// another module's (92144750 gives its handle), not dash.xex's. flags is the
// value 922D29F0 hands back with the file (its last argument); what it means
// is open. Ids with no file (Achievements, ActiveDownloads, NewArrivals,
// Spotlight) fail with E_INVALIDARG; ScriptSlot (16) goes to 921FA578.
struct EpixSceneFile { const wchar_t* package; const wchar_t* file; unsigned flags; };
static const EpixSceneFile kEpixSceneFiles[kSceneCount] = {
    { 0, 0, 0 },                                            // Achievements
    { 0, 0, 0 },                                            // ActiveDownloads
    { L"slots", L"TraySlotScene.xur", 0x20 },               // DvdTray
    { L"slots", L"GamesSlotScene.xur", 0x20 },              // GameLibrary
    { L"slots", L"GamerCardSlotContainerScene.xur", 0xA0 }, // GamerCard
    { L"slots", L"HdDvdTraySlotScene.xur", 0x20 },          // HdDvdTray
    { 0, 0, 0 },                                            // NewArrivals
    { L"arcade", L"2500_metaRecentGame.xur", 0 },           // PlayedGames
    { 0, 0, 0 },                                            // Spotlight
    { L"slots", L"VideoSlotScene.xur", 0x20 },              // VideoLibrary
    { L"homepage", L"details.xur", 0 },                     // TempDetails
    { L"slots", L"MediaCenterSlotScene.xur", 0x20 },        // MediaCenter
    { L"slots", L"MediaRoomSlotScene.xur", 0x20 },          // MediaRoom
    { L"slots", L"SettingsSlotScene.xur", 0x20 },           // Settings
    { L"extslots", L"SolutionsSlotScene.xur", 0x20 },       // Solutions
    { L"homepage", L"advert.xur", 0x1C0 },                  // Advert
    { 0, 0, 0x18 },                                         // ScriptSlot (921FA578)
    { L"slots", L"MusicSlotScene.xur", 0x20 },              // MusicLibrary
    { L"slots", L"PhotosSlotScene.xur", 0x20 },             // PictureLibrary
    { L"firstrun", L"WhatsNewSlotScene.xur", 0 },           // WhatsHot
    { L"firstrun", L"XboxBasicsSlotScene.xur", 0 },         // XboxBasics
    { L"firstrun", L"StorageUpsellSlotScene.xur", 0 },      // StorageUpsell
    { L"firstrun", L"NxeVideoSlotScene.xur", 0 },           // NxeVideo
    { L"firstrun", L"HideWelcomeSlotScene.xur", 0 },        // HideWelcome
    { L"firstrun", L"OfflinePromotionsSlotScene.xur", 0 },  // OfflinePromotions
    { L"firstrun", L"OfflineVideoSlotScene.xur", 0 },       // OfflineVideo
    { L"firstrun", L"OfflineFriendsSlotScene.xur", 0 },     // OfflineFriends
    { L"firstrun", L"OfflineGamesSlotScene.xur", 0 },       // OfflineGames
    { L"firstrun", L"OfflineInsideXboxSlotScene.xur", 0 },  // OfflineInsideXbox
};

// --- Conditions ----------------------------------------------------------------
// A <condition> is "[!]Name(arg,arg...)" (922CA080: an optional "!", the name
// up to "(", the arguments split at "," and ")"). Names: the table at 92027D78
// (21 entries). 0 and 1 are text functions (%EvResStr(...)% in a
// <description>), 3 to 21 conditions, each evaluated by 922CA280 (a switch on
// the number; its jump table at 92027EA0) into a value at +20h of the parsed
// condition. A condition that doesn't parse or evaluate drops its slot or its
// channel; one that evaluates is kept with the slot or channel (922D4B58 /
// 922D5620), and Holds() is what decides whether it shows: 922D4190 (a
// slot) and 922D45C8 (a channel) count one with no condition, or whose
// condition holds (922C8B78), as shown.
enum EpixFunction {
    kFnUnknown = -1,
    kFnEvResStr = 0,                    // %EvResStr(IDS_x)%: the homepage package's strings.xus (922C8BA0)
    kFnEvComResStr = 1,                 // %EvComResStr(IDS_x)%: the common strings (921F60E0)
    kFnCamerAttached = 3,               // EcoCamerAttached: below the jump table's range (4-21), so 0
    kFnLiveTier = 4,                    // EcoLiveTier(None|Silver|Gold)        922C8F68
    kFnHdDvdInstalled = 5,              // EcoHdDvdInstalled                    921FFA68
    kFnHardDiskConnected = 6,           // EcoHardDiskConnected: bit 20h of the word at *(92000C08)
    kFnMediaroomEnabled = 7,            // EcoMediaroomEnabled: 92741954 succeeds
    kFnGameOfferAvailable = 8,          // EcoGameOfferAvailable                922C9DD8(1, 1)
    kFnVideoOfferAvailable = 9,         // EcoVideoOfferAvailable               922C9DD8(0, 1)
    kFnGamerZone = 10,                  // EcoGamerZone                         922C90D8
    kFnGamePlayed = 11,                 // EcoGamePlayed                        922C9158
    kFnGamePlayedAndOfferNotAvailable = 12,  //                                 922C9E88
    kFnConnectedToLive = 13,            // EcoConnectedToLive                   9213F278
    kFnExperienceMode = 14,             // EcoExperienceMode(Core|Full|Updating) 922C9280
    kFnInLiveLocale = 15,               // EcoInLiveLocale: 922C89F8 is non-zero
    kFnVideoMarketplaceAvailable = 16,  // EcoVideoMarketplaceAvailable: 922C8A48 bit 3
    kFnInsideXboxAvailable = 17,        // EcoInsideXboxAvailable: 922C8A48 bit 4
    kFnShowWelcomeChannel = 18,         // EcoShowWelcomeChannel                922C8BF8
    kFnEventsAvailable = 19,            // EcoEventsAvailable: 922C8A48 bit 5
    kFnUserMembershipMilestone = 20,    // EcoUserMembershipMilestone           922C9318
    kFnSubscriptionType = 21,           // EcoSubscriptionType(None|Rec|Pro|Family|Underground) 922C8FF8
    kFnCount = 22
};
static const char* const kEpixFunctionNames[kFnCount] = {
    "%EvResStr", "%EvComResStr", 0, "EcoCamerAttached", "EcoLiveTier", "EcoHdDvdInstalled",
    "EcoHardDiskConnected", "EcoMediaroomEnabled", "EcoGameOfferAvailable",
    "EcoVideoOfferAvailable", "EcoGamerZone", "EcoGamePlayed",
    "EcoGamePlayedAndOfferNotAvailable", "EcoConnectedToLive", "EcoExperienceMode",
    "EcoInLiveLocale", "EcoVideoMarketplaceAvailable", "EcoInsideXboxAvailable",
    "EcoShowWelcomeChannel", "EcoEventsAvailable", "EcoUserMembershipMilestone",
    "EcoSubscriptionType",
};
// The argument names (92027E20-92027E74): EcoLiveTier None 0, Silver 3, Gold 6;
// EcoSubscriptionType None 0, Rec 1, Pro 2, Family 3, Underground 4;
// EcoExperienceMode Core 1, Full 2, Updating 4.

// The parsed condition (34h bytes, 922C9C88).
struct EpixCondition {
    std::string text;                   // as written
    bool negate;                        // +28 a leading "!"
    EpixFunction function;              // +18
    std::vector<std::string> args;      // +0C, a list
    unsigned value;                     // +20 the evaluated value (922CA280)
    EpixCondition() : negate(false), function(kFnUnknown), value(0) {}
    // 922C8B78: the value, or with "!" whether it's 0.
    bool Holds() const { return negate ? value == 0 : value != 0; }
};

// --- The parsed home page ------------------------------------------------------

// An <onclick> (an object of 30h bytes, 922CCD88). A slot has up to 4
// (slot +50h..+5Ch), one per button.
struct EpixOnClick {
    std::string action;                 // +00 <action> (checked against EpixAction)
    EpixAction actionId;
    std::string cmd;                    // +04 <cmd>
    EpixCommand command;                // <cmd> looked up (922D3738), when the A press runs it
    std::string param[7];               // +08..+20 <param> or <param1>, <param2>..<param7>
    std::wstring helptext;              // +24 <helptext>, its %...% text resolved (922CA4A8)
    unsigned button;                    // +28 <button>, a VK_PAD_ code (0 if none)
    unsigned postaction;                // +2C <postaction>, a VK_PAD_ code (0 if none)
    EpixOnClick() : actionId(kActionUnknown), command(kCmdUnknown), button(0), postaction(0) {}
};

// An <epix> object: what a slot shows (922D4408; its <id> must be new in the
// channel, 922D55B0, or the channel fails).
struct EpixObject {
    std::string id;                     // +10 <id>
    EpixFormat format;                  // +0C <format>
    std::string path;                   // +14 <path> (the first one only)
    std::string param;                  // +18 <param> (the first one only)
    EpixSceneId scene;                  // <path> looked up (920289C8), for kFormatEpixScene
    EpixObject() : format(kFormatEmpty), scene(kSceneUnknown) {}
};

// A slot's rating (+70, 922DDAB8): <rating> as a number. 0FEDCDEFh, the
// value it starts with, is "none": never blocked (922DDB28). Any other value
// is checked by 922DDE90 (parental settings: open), and a slot it blocks
// isn't shown.
static const unsigned kEpixNoRating = 0x0FEDCDEF;

// A <slot> (E8h bytes, 922D5A88; at most 64 a channel, 922D6018).
struct EpixSlot {
    std::string name;                   // +20 <name> (as written; not shown: the strings come from the descriptions)
    std::wstring description;           // +14 <description>   (%...% resolved, 922CA4A8)
    std::wstring description2;          // +18 <description2>
    std::wstring description3;          // +1C <description3>: the panel's TITLE (922CF950)
    std::string epixid;                 // +3C <epixid>: the EpixObject it shows
    // The objects, resolved when the channel closes (922D5B70 for each slot,
    // from 922D60B8); indexes into the channel's epix, -1 if none:
    int sceneObject;                    // +4C the <epixid> object when its format is EpixScene
    int otherObject;                    // +40 the <epixid> object in any other format
    std::string shallowimg;             // +44 <shallowimg>. If it ends ".jpg", ".png" or ".jpeg"
                                        //     (922D9F40) it becomes an IMG object of its own
                                        //     (+48, 922D4408: format 6, path = shallowimg); else
                                        //     it's dropped
    std::string imageBoxstyle;          // that image object's +1C: boxstyle, or "nogradient" when the
                                        //     slot has no boxstyle and no description / description2
                                        //     (922D5C14; the same for an IMG <epixid> object, 922D5C88)
    std::string boxstyle;               // +28 <boxstyle>
    std::string initdata;               // +2C <initdata> (922F1990)
    int reflection;                     // +30 <reflection> yes 1 / no 0 (927F27E8; a miss is -1). Starts 1.
                                        //     0 adds "|REFLECT|FALSE" to the panel's init text (922CF94C)
    bool shadow;                        // +34 starts 1; boxstyle "transnograd" or "transpic"
                                        //     clears it (922D5090); 0 adds "|SHADOW|FALSE" (922CF930)
    EpixTracking tracking;              // +38 <tracking>. Starts 4
    bool visible;                       // +68 <visible>: "no" clears it. Starts 1
    unsigned rating;                    // +70 <rating> (base 10; text left over gives FFFFFFFFh, 922DB634)
    bool hasCondition;
    EpixCondition condition;            // +60 <condition> (922D4B58)
    std::vector<EpixOnClick> onclick;   // +50 up to 4
    EpixSlot() : sceneObject(-1), otherObject(-1), reflection(1), shadow(true), tracking(kTrackingAll),
                 visible(true), rating(kEpixNoRating), hasCondition(false) {}
    // 922D4190: no condition, or it holds.
    bool ConditionHolds() const { return !hasCondition || condition.Holds(); }
    // Whether the strip gets the slot (922D19A0): it's <visible>, and 922D5D80
    // passes it: its rating doesn't block it and its condition holds.
    // (ratingBlocks: 922DDB28, false for kEpixNoRating.)
    bool Shown(bool ratingBlocks) const { return visible && !ratingBlocks && ConditionHolds(); }
    // The onclick for a button (VK_PAD_A for the A press), or 0.
    const EpixOnClick* OnClick(unsigned vk) const
    {
        for (size_t i = 0; i < onclick.size(); i++)
            if (onclick[i].button == vk)
                return &onclick[i];
        return 0;
    }
};

// <epixapp>: a channel filled by another module (communitychannel.xml's
// livepack.xex). +54 of the channel (24h bytes, 922D6140).
struct EpixApp {
    std::string id;                     // +00 <id>
    std::string path;                   // +04 <path>
};

// A <channel> (64h bytes, 922D5F20; at most 32 a home page, 922CEB00): its
// <id> and <definitionpath> from emb_homepage.xml, the rest from its
// <channeldef>, inline or in the file definitionpath names. 922DA5D8 parses
// the definition straight into the channel.
struct EpixChannel {
    std::string id;                     // +18 <id>
    std::string definitionpath;         // +20 <definitionpath> ("epix://<file>": the homepage package)
    std::wstring description;           // +1C <description>: the channel's name (%...% resolved)
    unsigned spacing;                   // +50 <spacing>, clamped to 200..1100 (922DBA44). Starts 510 (1FEh)
    unsigned pass1slots;                // +5C <pass1slots>; 64 or more becomes 1 (922DBA04). Starts 1
    bool enabled;                       // +58 starts 1. <epixapp> clears it, its <enabled>yes</enabled>
                                        //     sets it again; a channel with an <epixapp> and no slots
                                        //     is cleared (922D6118). A cleared channel isn't shown
    bool hasCondition;
    EpixCondition condition;            // +48 <condition> (922D5620). One that doesn't parse or
                                        //     evaluate fails the definition, and the channel is dropped
    bool hasApp;
    EpixApp app;                        // +54
    // +2C <figurehead>: a slot of its own (made with the channel), outside
    // the slot list; only its <epixid> and <shallowimg> are read (state 4),
    // and its object is resolved as the slots' are (922D60F0). Its IMG
    // object's path is the channel's ICON; with none, ICON is
    // "sharedres://ico_64x_xboxlive.png" (922D44E0).
    EpixSlot figurehead;
    std::vector<EpixSlot> slots;        // +30 in file order (those whose condition failed to parse are gone)
    std::vector<EpixObject> epix;       // +3C (+44 the count)
    bool loaded;                        // the definition parsed: one that fails drops the channel (922CF148)
    EpixChannel() : spacing(510), pass1slots(1), enabled(true), hasCondition(false), hasApp(false), loaded(false) {}
    // 922D45C8: no condition, or it holds.
    bool ConditionHolds() const { return !hasCondition || condition.Holds(); }
    // Whether the strip gets the channel (922D21F8): its condition holds and it's enabled.
    bool Shown() const { return loaded && ConditionHolds() && enabled; }
};

// How the strip is filled (922D21F8, on the home page scene's message
// 080000C0h): channels go to MobyRootScene in list order, starting from the
// start channel (922CF260) and wrapping round to the ones before it; each
// shown channel is added (922D19A0, through MobyRootScene's 9248F280) with
// the text
//   "TITLE|<description>|ICON|<icon>|STEP|<spacing>"   (92028394)
// and then each of its shown slots (922CF868, through 9248E980).
// The start channel (922CF260): the home page's one-shot override (+58) if
// set, else <defaultchannelid>. For emb_homepage.xml and homepage.xml, it's
// "WELCOME" instead (if there's such a channel) when bit 08000000h of the
// console's retail flags (ExGetXConfigSetting user category 3, setting 0Ch)
// is clear.
static const unsigned kEpixRetailFlagWelcomeSeen = 0x08000000;

struct EpixHomePage {
    std::string defaultchannelid;       // +54 <defaultchannelid>
    std::vector<EpixChannel> channels;  // in file order
    // The channel with an id, or -1. Ids are compared without case, as
    // 9199's parser compares its names (9214C3B0: ASCII letters only).
    int Find(const std::string& id) const
    {
        for (size_t i = 0; i < channels.size(); i++)
            if (SameText(channels[i].id, id))
                return (int)i;
        return -1;
    }
    static bool SameText(const std::string& a, const std::string& b)
    {
        if (a.size() != b.size())
            return false;
        for (size_t i = 0; i < a.size(); i++) {
            char x = a[i], y = b[i];
            if (x >= 'A' && x <= 'Z') x = (char)(x | 0x20);
            if (y >= 'A' && y <= 'Z') y = (char)(y | 0x20);
            if (x != y)
                return false;
        }
        return true;
    }
};

} // namespace nxe
