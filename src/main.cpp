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
#include <vector>

namespace logs = SKSE::log;

namespace Sound
{
	// Fades the game's master sound category and always returns it to the value it had.
	constexpr RE::FormID kMaster = 0x000EB803;
	std::mutex lock;
	float original = -1.0f;
	float wakeSeconds = 0.0f;
	std::chrono::steady_clock::time_point wakeStart;

	RE::BGSSoundCategory* Master() { return RE::TESForm::LookupByID<RE::BGSSoundCategory>(kMaster); }

	void SetLevel(float a_level)
	{
		std::scoped_lock l(lock);
		if (auto* master = Master()) {
			if (original < 0.0f) {
				original = master->GetCategoryVolume();
			}
			master->SetCategoryVolume(original * std::clamp(a_level, 0.0f, 1.0f));
		}
	}

	void Reset()
	{
		std::scoped_lock l(lock);
		wakeSeconds = 0.0f;
		if (original >= 0.0f) {
			if (auto* master = Master()) {
				master->SetCategoryVolume(original);
			}
			original = -1.0f;
		}
	}

	void Wake(float a_seconds)
	{
		std::scoped_lock l(lock);
		wakeSeconds = (std::max)(a_seconds, 0.05f);
		wakeStart = std::chrono::steady_clock::now();
	}

	void Tick()
	{
		float level = 0.0f;
		{
			std::scoped_lock l(lock);
			if (wakeSeconds <= 0.0f) {
				return;
			}
			level = std::chrono::duration<float>(std::chrono::steady_clock::now() - wakeStart).count() / wakeSeconds;
		}
		if (level >= 1.0f) {
			Reset();
		} else {
			SetLevel(level);
		}
	}
}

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

	bool Active()
	{
		std::scoped_lock l(lock);
		return active;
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
		Sound::SetLevel(1.0f - t);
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
}

namespace Prompt
{
	using Clock = std::chrono::steady_clock;

	// Sizes in HUD units (the HUD is 720 units high at any resolution).
	constexpr double kWidth = 170.0, kHeight = 38.0, kMargin = 40.0;
	constexpr float kMouseScale = 0.6f;
	constexpr auto kCursorIdle = std::chrono::milliseconds(1500);

	std::mutex lock;
	bool shown = false;
	bool cursorVisible = false;
	bool refreshQueued = false;
	float left = 0, top = 0, right = 0, bottom = 0;  // visible HUD area
	float curX = 0, curY = 0;
	Clock::time_point lastMove;

	RE::GPtr<RE::GFxMovieView> Hud()
	{
		auto ui = RE::UI::GetSingleton();
		auto menu = ui ? ui->GetMenu(RE::HUDMenu::MENU_NAME) : nullptr;
		return menu ? menu->uiMovie : nullptr;
	}

	bool Over()
	{
		return curX >= right - kMargin - kWidth && curX <= right - kMargin &&
		       curY >= bottom - kMargin - kHeight && curY <= bottom - kMargin;
	}

	void Call(RE::GFxValue& a_clip, const char* a_name, std::initializer_list<double> a_numbers)
	{
		std::vector<RE::GFxValue> args;
		for (double n : a_numbers) {
			args.emplace_back(n);
		}
		a_clip.Invoke(a_name, nullptr, args.data(), args.size());
	}

	void Shape(RE::GFxValue& a_clip, double a_color, double a_alpha, std::initializer_list<std::pair<double, double>> a_points)
	{
		Call(a_clip, "beginFill", { a_color, a_alpha });
		bool first = true;
		for (const auto& [x, y] : a_points) {
			Call(a_clip, first ? "moveTo" : "lineTo", { x, y });
			first = false;
		}
		Call(a_clip, "lineTo", { a_points.begin()->first, a_points.begin()->second });
		a_clip.Invoke("endFill");
	}

	bool Child(RE::GFxMovieView* a_movie, RE::GFxValue& a_parent, const char* a_name, double a_depth, const char* a_path, RE::GFxValue& a_out)
	{
		const RE::GFxValue args[2]{ RE::GFxValue(a_name), RE::GFxValue(a_depth) };
		RE::GFxValue ignored;
		a_parent.Invoke("createEmptyMovieClip", &ignored, args, 2);
		return a_movie->GetVariable(&a_out, a_path) && a_out.IsObject();
	}

	// Runs on the UI thread.
	void Refresh()
	{
		bool cursor = false, over = false;
		float x = 0, y = 0;
		{
			std::scoped_lock l(lock);
			refreshQueued = false;
			if (!shown) {
				return;
			}
			cursor = cursorVisible;
			over = cursor && Over();
			x = curX;
			y = curY;
		}
		auto movie = Hud();
		if (!movie) {
			return;
		}
		RE::GFxValue clip;
		if (movie->GetVariable(&clip, "_root.AHHHSkipPrompt.cursor") && clip.IsObject()) {
			clip.SetMember("_x", RE::GFxValue(static_cast<double>(x)));
			clip.SetMember("_y", RE::GFxValue(static_cast<double>(y)));
			clip.SetMember("_visible", RE::GFxValue(cursor));
		}
		if (movie->GetVariable(&clip, "_root.AHHHSkipPrompt.button") && clip.IsObject()) {
			clip.SetMember("_alpha", RE::GFxValue(over ? 100.0 : 70.0));
		}
	}

	void QueueRefresh()
	{
		// Caller holds the lock.
		if (!refreshQueued) {
			refreshQueued = true;
			SKSE::GetTaskInterface()->AddUITask([] { Refresh(); });
		}
	}

	void Hide()
	{
		{
			std::scoped_lock l(lock);
			shown = false;
			cursorVisible = false;
		}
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

		const auto rect = movie->GetVisibleFrameRect();
		RE::GFxValue root, clip, button, cursor, field;
		if (!movie->GetVariable(&root, "_root") || !root.IsObject() ||
			!Child(movie.get(), root, "AHHHSkipPrompt", 99000.0, "_root.AHHHSkipPrompt", clip) ||
			!Child(movie.get(), clip, "button", 1.0, "_root.AHHHSkipPrompt.button", button) ||
			!Child(movie.get(), clip, "cursor", 2.0, "_root.AHHHSkipPrompt.cursor", cursor)) {
			logs::warn("prompt: could not add to the HUD");
			return;
		}

		button.SetMember("_x", RE::GFxValue(rect.right - kMargin - kWidth));
		button.SetMember("_y", RE::GFxValue(rect.bottom - kMargin - kHeight));
		Shape(button, 0xFFFFFF, 55.0, { { 0, 0 }, { kWidth, 0 }, { kWidth, kHeight }, { 0, kHeight } });
		Shape(button, 0x000000, 100.0, { { 1, 1 }, { kWidth - 1, 1 }, { kWidth - 1, kHeight - 1 }, { 1, kHeight - 1 } });

		const RE::GFxValue fieldArgs[6]{ RE::GFxValue("label"), RE::GFxValue(1.0), RE::GFxValue(0.0),
			RE::GFxValue(4.0), RE::GFxValue(kWidth), RE::GFxValue(kHeight) };
		RE::GFxValue ignored;
		button.Invoke("createTextField", &ignored, fieldArgs, 6);
		if (movie->GetVariable(&field, "_root.AHHHSkipPrompt.button.label") && field.IsObject()) {
			field.SetMember("selectable", RE::GFxValue(false));
			field.SetMember("embedFonts", RE::GFxValue(true));
			field.SetMember("html", RE::GFxValue(true));
			const std::string html = "<p align='center'><font face='$EverywhereMediumFont' size='20' color='#FFFFFF'>" + a_text + "</font></p>";
			RE::GFxValue value;
			movie->CreateString(&value, html.c_str());
			field.SetMember("htmlText", value);
		} else {
			logs::warn("prompt: text field not created");
		}

		Shape(cursor, 0x000000, 100.0, { { -1, -2 }, { 15, 14 }, { 8, 15 }, { -1, 23 } });
		Shape(cursor, 0xFFFFFF, 100.0, { { 1, 2 }, { 12, 13 }, { 7, 13 }, { 1, 19 } });
		cursor.SetMember("_visible", RE::GFxValue(false));

		std::scoped_lock l(lock);
		left = rect.left;
		top = rect.top;
		right = rect.right;
		bottom = rect.bottom;
		// The pointer starts just up and left of the button, so it takes a short move to reach it.
		curX = right - static_cast<float>(kMargin + kWidth) - 60.0f;
		curY = bottom - static_cast<float>(kMargin + kHeight) - 40.0f;
		shown = true;
		QueueRefresh();
		logs::info("prompt shown, visible area {:.0f},{:.0f} to {:.0f},{:.0f}", left, top, right, bottom);
	}

	// Called every frame: the pointer goes away once the mouse has been still for a moment.
	void Tick()
	{
		std::scoped_lock l(lock);
		if (shown && cursorVisible && Clock::now() - lastMove > kCursorIdle) {
			cursorVisible = false;
			QueueRefresh();
		}
	}

	class Mouse final : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			if (!a_event) {
				return RE::BSEventNotifyControl::kContinue;
			}
			bool clicked = false;
			{
				std::scoped_lock l(lock);
				auto ui = RE::UI::GetSingleton();
				if (!shown || !ui || ui->GameIsPaused()) {
					return RE::BSEventNotifyControl::kContinue;
				}
				for (auto* e = *a_event; e; e = e->next) {
					if (e->GetEventType() == RE::INPUT_EVENT_TYPE::kMouseMove) {
						const auto* move = static_cast<RE::MouseMoveEvent*>(e);
						if (move->mouseInputX || move->mouseInputY) {
							curX = std::clamp(curX + move->mouseInputX * kMouseScale, left, right);
							curY = std::clamp(curY + move->mouseInputY * kMouseScale, top, bottom);
							lastMove = Clock::now();
							cursorVisible = true;
							QueueRefresh();
						}
					} else if (e->GetEventType() == RE::INPUT_EVENT_TYPE::kButton && e->GetDevice() == RE::INPUT_DEVICE::kMouse) {
						const auto* button = e->AsButtonEvent();
						if (button && button->GetIDCode() == 0 && button->IsDown() && cursorVisible && Over()) {
							clicked = true;
						}
					}
				}
			}
			if (clicked) {
				logs::info("prompt clicked");
				SKSE::ModCallbackEvent event{ "ESHI_SkipClicked", "", 0.0f, nullptr };
				SKSE::GetModCallbackEventSource()->SendEvent(&event);
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	void Install()
	{
		static Mouse mouse;
		if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
			input->AddEventSink(&mouse);
		}
	}
}

// If the move to Helgen brings up a loading screen, it is painted black so the blackout holds.
namespace LoadingCover
{
	class Sink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
		{
			if (a_event && a_event->opening && a_event->menuName == RE::LoadingMenu::MENU_NAME && PassOut::Active()) {
				auto ui = RE::UI::GetSingleton();
				auto menu = ui ? ui->GetMenu(RE::LoadingMenu::MENU_NAME) : nullptr;
				RE::GFxValue root, cover;
				if (menu && menu->uiMovie && menu->uiMovie->GetVariable(&root, "_root") &&
					Prompt::Child(menu->uiMovie.get(), root, "AHHHSkipCover", 99000.0, "_root.AHHHSkipCover", cover)) {
					Prompt::Shape(cover, 0x000000, 100.0, { { -4000, -4000 }, { 6000, -4000 }, { 6000, 6000 }, { -4000, 6000 } });
					logs::info("loading screen covered");
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}
	};

	void Install()
	{
		static Sink sink;
		if (auto* ui = RE::UI::GetSingleton()) {
			ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
		}
	}
}

namespace Frame
{
	struct CameraUpdate
	{
		static void thunk(RE::PlayerCamera* a_this)
		{
			func(a_this);
			PassOut::Apply(a_this->cameraRoot.get());
			Sound::Tick();
			Prompt::Tick();
		}
		static inline REL::Relocation<decltype(thunk)> func;
	};

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCamera[0] };
		CameraUpdate::func = vtbl.write_vfunc(0x2, CameraUpdate::thunk);
	}
}

namespace SceneCut
{
	std::mutex lock;
	std::unordered_map<RE::BGSSceneActionDialogue*, RE::TESTopic*> topics;
	std::unordered_map<RE::BGSSceneActionTimer*, float> timers;
	std::unordered_map<RE::BGSScenePhase*, RE::TESConditionItem*> endings;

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
		// A phase ends as soon as its completion conditions pass. Bethesda's own scene already
		// holds the two we need: "Lokir is alive" opens phase 6 and "Lokir is dead" closes 11.
		// Lending them out ends 0-10 at once, leaves 11 waiting for his death, then ends 12-13.
		constexpr std::uint32_t kAliveFrom = 6, kDeadAt = 11;
		if (a_firstKept == 14 && a_scene->phases.size() > 14 && a_scene->phases[kAliveFrom] && a_scene->phases[kDeadAt]) {
			auto* alive = a_scene->phases[kAliveFrom]->startConditions.head;
			auto* dead = a_scene->phases[kDeadAt]->completionConditions.head;
			for (std::uint32_t i = 0; alive && dead && i < 14; ++i) {
				auto* phase = a_scene->phases[i];
				auto* want = i < kDeadAt ? alive : dead;
				if (phase && i != kDeadAt && phase->completionConditions.head != want) {
					endings.try_emplace(phase, phase->completionConditions.head);
					phase->completionConditions.head = want;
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
		for (auto& [phase, head] : endings) {
			phase->completionConditions.head = head;
		}
		endings.clear();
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
	void EndPassOut(Tag, float a_seconds)
	{
		PassOut::End();
		Sound::Wake(a_seconds);
	}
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
	logs::info("AHHH SKIP! v0.3.0 loading on Skyrim {}", a_skse->RuntimeVersion().string());

	Frame::Install();
	SKSE::GetPapyrusInterface()->Register(Papyrus::Register);
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		// A load or a new game in the same session must start from the untouched scene and view.
		if (a_msg->type == SKSE::MessagingInterface::kPreLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) {
			PassOut::End();
			Sound::Reset();
			SceneCut::Restore();
		} else if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			Prompt::Install();
			LoadingCover::Install();
		}
	});
	return true;
}
