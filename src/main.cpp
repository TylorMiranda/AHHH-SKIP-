// AHHH SKIP! native half: the pass-out camera, the corner prompt, and our cut of the
// roll-call scene. The scene is edited in memory only and put back afterwards.
#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <string>
#include <unordered_map>

namespace logs = SKSE::log;

namespace PassOut
{
	using Clock = std::chrono::steady_clock;

	constexpr float kPitch = 62.0f * 0.01745329f;  // how far the view tips down
	constexpr float kRoll = 14.0f * 0.01745329f;   // sideways lean of the head
	constexpr float kDrop = 22.0f;                 // units the head sinks

	std::mutex lock;
	bool active = false;
	float duration = 2.5f;
	Clock::time_point start;
	bool haveLast = false;
	RE::NiTransform base, written;

	void Begin(float a_seconds)
	{
		std::scoped_lock l(lock);
		duration = (std::max)(a_seconds, 0.1f);
		start = Clock::now();
		haveLast = false;
		active = true;
	}

	void End()
	{
		std::scoped_lock l(lock);
		active = false;
	}

	RE::NiMatrix3 Mul(const RE::NiMatrix3& a, const RE::NiMatrix3& b)
	{
		RE::NiMatrix3 r;
		for (int i = 0; i < 3; ++i) {
			for (int j = 0; j < 3; ++j) {
				r.entry[i][j] = a.entry[i][0] * b.entry[0][j] + a.entry[i][1] * b.entry[1][j] + a.entry[i][2] * b.entry[2][j];
			}
		}
		return r;
	}

	bool Same(const RE::NiTransform& a, const RE::NiTransform& b)
	{
		for (int i = 0; i < 3; ++i) {
			for (int j = 0; j < 3; ++j) {
				if (a.rotate.entry[i][j] != b.rotate.entry[i][j]) {
					return false;
				}
			}
		}
		return a.translate.x == b.translate.x && a.translate.y == b.translate.y && a.translate.z == b.translate.z;
	}

	void Apply(RE::NiNode* a_root)
	{
		std::scoped_lock l(lock);
		if (!active || !a_root) {
			return;
		}
		// If the engine did not rewrite the node this frame, start again from its last own value
		// so the tilt never adds up on itself.
		if (!haveLast || !Same(a_root->local, written)) {
			base = a_root->local;
		}

		const float t = std::clamp(std::chrono::duration<float>(Clock::now() - start).count() / duration, 0.0f, 1.0f);
		// A small nod that recovers, then the head goes down for good.
		const float nod = 0.12f * std::sin(std::clamp(t / 0.4f, 0.0f, 1.0f) * 3.14159265f);
		const float fall = std::pow(std::clamp((t - 0.25f) / 0.75f, 0.0f, 1.0f), 2.2f);
		const float pitch = kPitch * (std::min)(nod + fall, 1.0f);
		const float roll = kRoll * fall;

		// Node axes: X right, Y forward, Z up.
		RE::NiMatrix3 p, r;
		p.entry[1][1] = std::cos(pitch);
		p.entry[1][2] = std::sin(pitch);
		p.entry[2][1] = -std::sin(pitch);
		p.entry[2][2] = std::cos(pitch);
		r.entry[0][0] = std::cos(roll);
		r.entry[0][2] = std::sin(roll);
		r.entry[2][0] = -std::sin(roll);
		r.entry[2][2] = std::cos(roll);

		a_root->local = base;
		a_root->local.rotate = Mul(base.rotate, Mul(p, r));
		a_root->local.translate.z -= kDrop * fall;
		a_root->world.rotate = a_root->local.rotate;
		a_root->world.translate = a_root->local.translate;
		written = a_root->local;
		haveLast = true;

		RE::NiUpdateData data{};
		a_root->Update(data);
	}

	struct CameraUpdate
	{
		static void thunk(RE::PlayerCamera* a_this)
		{
			func(a_this);
			Apply(a_this->cameraRoot.get());
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCamera[0] };
		CameraUpdate::func = vtbl.write_vfunc(0x2, CameraUpdate::thunk);
	}
}

namespace Prompt
{
	constexpr const char* kClip = "AHHHSkipPrompt";

	RE::GPtr<RE::GFxMovieView> Hud()
	{
		auto ui = RE::UI::GetSingleton();
		auto menu = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
		return menu ? menu->uiMovie : nullptr;
	}

	void Hide()
	{
		if (auto movie = Hud()) {
			RE::GFxValue clip;
			if (movie->GetVariable(&clip, "_root.AHHHSkipPrompt") && clip.IsObject()) {
				clip.Invoke("removeMovieClip");
			}
		}
	}

	void Show(const std::string& a_text)
	{
		auto movie = Hud();
		if (!movie) {
			logs::warn("prompt: no HUD movie");
			return;
		}
		Hide();

		RE::GFxValue root, clip, field;
		if (!movie->GetVariable(&root, "_root") || !root.IsObject()) {
			logs::warn("prompt: no HUD root");
			return;
		}
		const RE::GFxValue clipArgs[2]{ RE::GFxValue(kClip), RE::GFxValue(99000.0) };
		root.Invoke("createEmptyMovieClip", &clip, clipArgs, 2);
		if (!clip.IsObject()) {
			logs::warn("prompt: clip not created");
			return;
		}

		constexpr double w = 420.0, h = 36.0, margin = 42.0;
		const auto rect = movie->GetVisibleFrameRect();
		const RE::GFxValue fieldArgs[6]{ RE::GFxValue("label"), RE::GFxValue(1.0),
			RE::GFxValue(static_cast<double>(rect.right) - w - margin),
			RE::GFxValue(static_cast<double>(rect.bottom) - h - margin), RE::GFxValue(w), RE::GFxValue(h) };
		clip.Invoke("createTextField", &field, fieldArgs, 6);
		if (!movie->GetVariable(&field, "_root.AHHHSkipPrompt.label") || !field.IsObject()) {
			logs::warn("prompt: text field not created");
			return;
		}
		field.SetMember("selectable", RE::GFxValue(false));
		field.SetMember("embedFonts", RE::GFxValue(true));
		field.SetMember("html", RE::GFxValue(true));
		const std::string html = "<p align='right'><font face='$EverywhereMediumFont' size='22' color='#FFFFFF'>" + a_text + "</font></p>";
		RE::GFxValue value;
		movie->CreateString(&value, html.c_str());
		field.SetMember("htmlText", value);
		logs::info("prompt shown, visible area {:.0f},{:.0f} to {:.0f},{:.0f}", rect.left, rect.top, rect.right, rect.bottom);
	}
}

namespace SceneCut
{
	std::mutex lock;
	std::unordered_map<RE::BGSSceneActionDialogue*, RE::TESTopic*> topics;
	std::unordered_map<RE::BGSSceneActionTimer*, float> timers;

	// Blanks every line and timer that belongs wholly to phases before a_firstKept.
	std::int32_t Shorten(RE::BGSScene* a_scene, std::int32_t a_firstKept)
	{
		std::scoped_lock l(lock);
		std::int32_t changed = 0;
		for (auto* action : a_scene->actions) {
			if (!action || action->endPhase >= a_firstKept) {
				continue;
			}
			if (action->GetType() == RE::BGSSceneAction::Type::kDialogue) {
				auto* line = static_cast<RE::BGSSceneActionDialogue*>(action);
				if (line->topic) {
					topics.try_emplace(line, line->topic);
					line->topic = nullptr;
					++changed;
				}
			} else if (action->GetType() == RE::BGSSceneAction::Type::kTimer) {
				auto* timer = static_cast<RE::BGSSceneActionTimer*>(action);
				if (timer->timerSeconds > 0.05f) {
					timers.try_emplace(timer, timer->timerSeconds);
					timer->timerSeconds = 0.05f;
					++changed;
				}
			}
		}
		if (changed) {
			logs::info("scene {:08X}: {} lines and timers cut before phase {}", a_scene->GetFormID(), changed, a_firstKept);
		}
		return changed;
	}

	void Restore()
	{
		std::scoped_lock l(lock);
		if (!topics.empty() || !timers.empty()) {
			logs::info("scene restored: {} lines, {} timers", topics.size(), timers.size());
		}
		for (auto& [line, topic] : topics) {
			line->topic = topic;
		}
		for (auto& [timer, seconds] : timers) {
			timer->timerSeconds = seconds;
		}
		topics.clear();
		timers.clear();
	}
}

namespace Papyrus
{
	using Tag = RE::StaticFunctionTag*;

	void ShowPrompt(Tag, RE::BSFixedString a_text)
	{
		std::string text = a_text.c_str();
		SKSE::GetTaskInterface()->AddUITask([text] { Prompt::Show(text); });
	}
	void HidePrompt(Tag) { SKSE::GetTaskInterface()->AddUITask([] { Prompt::Hide(); }); }
	void BeginPassOut(Tag, float a_seconds)
	{
		logs::info("pass out, {:.1f}s", a_seconds);
		PassOut::Begin(a_seconds);
	}
	void EndPassOut(Tag) { PassOut::End(); }
	std::int32_t ShortenScene(Tag, RE::BGSScene* a_scene, std::int32_t a_firstKept)
	{
		return a_scene ? SceneCut::Shorten(a_scene, a_firstKept) : 0;
	}
	void RestoreScene(Tag) { SceneCut::Restore(); }
	std::int32_t GetScenePhase(Tag, RE::BGSScene* a_scene)
	{
		return a_scene && a_scene->isPlaying ? static_cast<std::int32_t>(a_scene->currentPhaseIndex) : -1;
	}
	void Log(Tag, RE::BSFixedString a_text) { logs::info("script: {}", a_text.c_str()); }

	bool Register(RE::BSScript::IVirtualMachine* a_vm)
	{
		constexpr std::string_view kScript = "ESHI_Native";
		a_vm->RegisterFunction("ShowPrompt", kScript, ShowPrompt);
		a_vm->RegisterFunction("HidePrompt", kScript, HidePrompt);
		a_vm->RegisterFunction("BeginPassOut", kScript, BeginPassOut);
		a_vm->RegisterFunction("EndPassOut", kScript, EndPassOut);
		a_vm->RegisterFunction("ShortenScene", kScript, ShortenScene);
		a_vm->RegisterFunction("RestoreScene", kScript, RestoreScene);
		a_vm->RegisterFunction("GetScenePhase", kScript, GetScenePhase);
		a_vm->RegisterFunction("Log", kScript, Log);
		return true;
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	logs::info("AHHH SKIP! v0.2.0 loading on Skyrim {}", a_skse->RuntimeVersion().string());

	PassOut::Install();
	SKSE::GetPapyrusInterface()->Register(Papyrus::Register);
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		// A load or a new game in the same session must start from the untouched scene and view.
		if (a_msg->type == SKSE::MessagingInterface::kPreLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) {
			PassOut::End();
			SceneCut::Restore();
		}
	});
	return true;
}
