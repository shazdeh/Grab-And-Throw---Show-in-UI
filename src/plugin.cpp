#include "logger.h"
#include "../external/SkyPrompt/API.hpp"
#include "SimpleIni.h"

std::string label;
SkyPromptAPI::Prompt grabPrompt{"", 0, 0, SkyPromptAPI::PromptType::kHintHoldAndKeep};
std::array<SkyPromptAPI::Prompt, 1> prompts = {grabPrompt};
SkyPromptAPI::ClientID clientID;
bool floatingPrompt = true;

class MyPromptSink : public SkyPromptAPI::PromptSink {
public:
    std::span<const SkyPromptAPI::Prompt> GetPrompts() const override { return prompts; };

    void ProcessEvent(SkyPromptAPI::PromptEvent event) const override {};
};

static MyPromptSink g_PromptSink;

bool ObjectIsThrowable(FormType type) {
    switch (type) {
        case FormType::AlchemyItem:
        case FormType::Weapon:
        case FormType::Armor:
        case FormType::Misc:
        case FormType::Scroll:
        case FormType::ProjectileArrow:
        case FormType::Ingredient:
        case FormType::Book:
        case FormType::SoulGem:
            return true;
        default:
            return false;
    }
}

class TheSink : public BSTEventSink<TESGrabReleaseEvent> {
    BSEventNotifyControl ProcessEvent(const TESGrabReleaseEvent* event, BSTEventSource<TESGrabReleaseEvent>*) {
        if (!event->grabbed) {
            SkyPromptAPI::RemovePrompt(&g_PromptSink, clientID);
        } else {
            auto ref = event->ref && event->ref.get() ? event->ref.get() : nullptr;
            if (ref && ObjectIsThrowable(ref->GetBaseObject()->GetFormType())) {
                prompts[0].text = label;
                if (floatingPrompt) {
                    prompts[0].refid = ref->GetFormID();
                }
                auto inputMgr = BSInputDeviceManager::GetSingleton();
                std::pair<RE::INPUT_DEVICE, uint32_t> key{INPUT_DEVICE::kKeyboard, 0};
                
                if (inputMgr && inputMgr->IsGamepadConnected()) {
                    key.first = INPUT_DEVICE::kGamepad;
                    key.second = ControlMap::GetSingleton()->GetMappedKey(
                        UserEvents::GetSingleton()->readyWeapon, RE::INPUT_DEVICE::kGamepad);
                } else {
                    key.second = ControlMap::GetSingleton()->GetMappedKey(UserEvents::GetSingleton()->readyWeapon,
                                                                          RE::INPUT_DEVICE::kKeyboard);
                }
                prompts[0].button_key = std::span{&key, 1};
                SkyPromptAPI::SendPrompt(&g_PromptSink, clientID);
            }
        }
        return BSEventNotifyControl::kContinue;
    }
};

void OnMessage(SKSE::MessagingInterface::Message* message) {
    if (message->type == SKSE::MessagingInterface::kDataLoaded) {
        clientID = SkyPromptAPI::RequestClientID();
        SkyPromptAPI::HandshakeKey handshake_key = 0x44444754;  // DDGT
        SkyPromptAPI::RequestHandshake(clientID, handshake_key, handshake_key);
        static TheSink thesink;
        ScriptEventSourceHolder::GetSingleton()->AddEventSink(&thesink);

        CSimpleIniA ini;
        std::string filePath = "Data/SKSE/Plugins/GrabAndThrowUI.ini";
        if (ini.LoadFile(filePath.c_str()) == SI_OK) {
            label = ini.GetValue("Main", "sLabel", "");
            floatingPrompt = ini.GetBoolValue("Main", "bFloatingPrompt", true);
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface *skse) {
    SetupLog();
    SKSE::Init(skse);
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    return true;
}
