/*
 * ra_stubs.cpp — Stub implementations for excluded RA subsystems, plus
 * skirmish multiplayer UI (Select_MPlayer_Game / Com_Scenario_Dialog).
 *
 * Provides link-time symbols for networking, DDE, multiplayer, and
 * remastered DLL code that was excluded from the SDL3 port build.
 */

#include "function.h"
#include "tcpip.h"
#include "dbg.h"
#include <time.h>

/* ---- Networking globals (types must match externs.h) ---- */
bool ConnectionLost = false;
void* PacketLater = nullptr;
bool GameStatisticsPacketSent = false;
bool PlanetWestwoodIsHost = false;
char PlanetWestwoodIPAddress[IP_ADDRESS_MAX] = {};
bool MPSuperWeaponDisable = false;
bool ShareAllyVisibility = false;
int ShowCommand = 0;
bool Server = false;
bool SpawnedFromWChat = false;

/* ---- Networking function stubs (signatures from function.h) ---- */
bool Client_Remote_Connect(void) { return false; }
void Net_Reconnect_Dialog(int, int, int, uint32_t) {}
int Reconnect_Modem(void) { return 0; }
bool Server_Remote_Connect(void) { return false; }
void Recalculate_Placement_Distances(void) {}
void Register_Game_End_Time(void) {}
void Register_Game_Start_Time(void) {}
void Send_Statistics_Packet(void) {}
int Surrender_Dialog(char const* text) {
	/* WWMessageBox::Process returns 0 for first button, 1 for second.
	** Surrender_Dialog returns 1 for "yes" and 0 for "cancel". */
	return WWMessageBox().Process(text, TXT_OK, TXT_CANCEL) == 0 ? 1 : 0;
}
int Surrender_Dialog(int text) {
	return Surrender_Dialog(Text_String(text));
}

/*=========================================================================
 * Select_MPlayer_Game -- Multiplayer game type selection dialog.
 *
 * Shows a dialog with Skirmish and Cancel buttons.  The original also had
 * Modem/Serial, Network (IPX), and Internet options — those are not
 * available in the SDL3 port.
 *=========================================================================*/
GameType Select_MPlayer_Game(void)
{
#ifdef __ANDROID__
	int d_btn_h = 14 * RESFACTOR;
#else
	int d_btn_h = 9 * RESFACTOR;
#endif
	int d_txt6_h = 7 * RESFACTOR;
	int d_margin = 7 * RESFACTOR;

	int d_dialog_w = 190 * RESFACTOR;
	int d_dialog_h = d_margin + d_txt6_h + d_margin + d_btn_h + d_margin + d_btn_h + d_margin + d_btn_h + d_margin;
	int d_dialog_x = (SeenBuff.Get_Width()  - d_dialog_w) / 2;
	int d_dialog_y = (SeenBuff.Get_Height() - d_dialog_h) / 2;
	int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);

	int d_skirmish_w = 80 * RESFACTOR;
	int d_skirmish_x = d_dialog_cx - d_skirmish_w / 2;
	int d_skirmish_y = d_dialog_y + d_margin + d_txt6_h + d_margin;

	int d_load_w = 80 * RESFACTOR;
	int d_load_x = d_dialog_cx - d_load_w / 2;
	int d_load_y = d_skirmish_y + d_btn_h + d_margin;

	int d_cancel_w = 60 * RESFACTOR;
	int d_cancel_x = d_dialog_cx - d_cancel_w / 2;
	int d_cancel_y = d_load_y + d_btn_h + d_margin;

	enum {
		BUTTON_SKIRMISH = 100,
		BUTTON_LOAD,
		BUTTON_CANCEL,
		NUM_OF_BUTTONS = 3,
	};

	KeyNumType input;
	bool process = true;
	GameType retval = GAME_NORMAL;
	int curbutton = 0;
	bool pressed = false;
	int selection;

	TextButtonClass skirmishbtn(BUTTON_SKIRMISH, TXT_SKIRMISH, TPF_BUTTON,
		d_skirmish_x, d_skirmish_y, d_skirmish_w, d_btn_h);
	TextButtonClass loadbtn(BUTTON_LOAD, TXT_LOAD_MISSION, TPF_BUTTON,
		d_load_x, d_load_y, d_load_w, d_btn_h);
	TextButtonClass cancelbtn(BUTTON_CANCEL, TXT_CANCEL, TPF_BUTTON,
		d_cancel_x, d_cancel_y, d_cancel_w, d_btn_h);

	TextButtonClass *buttons[NUM_OF_BUTTONS];
	buttons[0] = &skirmishbtn;
	buttons[1] = &loadbtn;
	buttons[2] = &cancelbtn;

	ControlClass *commands = &skirmishbtn;
	loadbtn.Add_Tail(*commands);
	cancelbtn.Add_Tail(*commands);

	buttons[curbutton]->Turn_On();

	Keyboard->Clear();
	Fancy_Text_Print(TXT_NONE, 0, 0, GadgetClass::Get_Color_Scheme(),
		TBLACK, TPF_CENTER | TPF_TEXT);

	Set_Logic_Page(SeenBuff);
	bool display = true;

	while (process) {
		Call_Back();

		if (display) {
			Hide_Mouse();
			Load_Title_Page(true);
			CCPalette.Set();
			Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
			Draw_Caption(TXT_SELECT_MPLAYER_GAME, d_dialog_x, d_dialog_y, d_dialog_w);
			commands->Flag_List_To_Redraw();
			Show_Mouse();
			display = false;
		}

		input = commands->Input();

		switch (input) {
			case (BUTTON_SKIRMISH | KN_BUTTON):
				selection = BUTTON_SKIRMISH;
				pressed = true;
				break;
			case (BUTTON_LOAD | KN_BUTTON):
				selection = BUTTON_LOAD;
				pressed = true;
				break;
			case (KN_ESC):
			case (BUTTON_CANCEL | KN_BUTTON):
				selection = BUTTON_CANCEL;
				pressed = true;
				break;
			case KN_UP:
			case KN_DOWN:
				buttons[curbutton]->Turn_Off();
				buttons[curbutton]->Flag_To_Redraw();
				curbutton = (curbutton + 1) % NUM_OF_BUTTONS;
				buttons[curbutton]->Turn_On();
				buttons[curbutton]->Flag_To_Redraw();
				break;
			case KN_RETURN:
				selection = curbutton + BUTTON_SKIRMISH;
				pressed = true;
				break;
			default:
				break;
		}

		if (pressed) {
			buttons[curbutton]->Turn_Off();
			buttons[curbutton]->Flag_To_Redraw();
			curbutton = selection - BUTTON_SKIRMISH;
			buttons[curbutton]->Turn_On();
			buttons[curbutton]->IsPressed = true;
			buttons[curbutton]->Draw_Me(true);

			switch (selection) {
				case BUTTON_SKIRMISH:
					Session.Type = GAME_SKIRMISH;
					retval = GAME_SKIRMISH;
					process = false;
					break;
				case BUTTON_LOAD:
					Session.Type = GAME_SKIRMISH;
					if (LoadOptionsClass(LoadOptionsClass::LOAD).Process()) {
						retval = GAME_SKIRMISH;
						process = false;
					} else {
						Session.Type = GAME_NORMAL;
						display = true;
					}
					break;
				case BUTTON_CANCEL:
					retval = GAME_NORMAL;
					process = false;
					break;
			}
			pressed = false;
		}
	}
	return retval;
}

/*=========================================================================
 * Com_Scenario_Dialog -- Skirmish scenario setup dialog.
 *
 * Presents map selection, house picker, AI player count, unit count,
 * credits, tech level, difficulty slider, and game options (bases,
 * ore growth, crates, shadow regrows).
 *
 * Returns true (start game) or false (cancel).
 *=========================================================================*/
int Com_Scenario_Dialog(bool skirmish)
{
	if (!skirmish) return 0;

	/*
	** Make sure scenario descriptions are loaded.
	*/
	if (Session.Scenarios.Count() == 0) {
		Session.Read_Scenario_Descriptions();
	}
	DBG("Com_Scenario_Dialog: %d scenarios loaded", Session.Scenarios.Count());
	for (int dbg_i = 0; dbg_i < min(Session.Scenarios.Count(), 5); dbg_i++) {
		DBG("  scenario[%d]: file=%s desc=%s", dbg_i,
			Session.Scenarios[dbg_i]->Get_Filename(),
			Session.Scenarios[dbg_i]->Description());
	}
	if (Session.Scenarios.Count() == 0) {
		ERR("Com_Scenario_Dialog: no multiplayer scenarios found (MISSIONS.PKT missing?)");
		return 0;
	}

	/* ----------------------------------------------------------------
	   Dialog layout
	   ---------------------------------------------------------------- */
	int d_margin = 7 * RESFACTOR;
	int d_border = 15 * RESFACTOR;                            /* inset from dialog edge to content (clears border graphics) */
	int d_txt_h = 7 * RESFACTOR;
#ifdef __ANDROID__
	int d_elem_h = 14 * RESFACTOR;
	int d_gauge_h = 8 * RESFACTOR;
	int d_slider_h = 12 * RESFACTOR;
	int d_options_h = 42 * RESFACTOR;
#else
	int d_elem_h = 9 * RESFACTOR;
	int d_gauge_h = 5 * RESFACTOR;
	int d_slider_h = 8 * RESFACTOR;
	int d_options_h = 28 * RESFACTOR;
#endif

	int d_dialog_w = 310 * RESFACTOR;

	/* Two columns: left = scenario list, right = options.
	** Interior width is the dialog minus left+right border insets
	** and a gap between columns. */
	int interior_w = d_dialog_w - d_border * 2;
	int col_gap = d_margin;
	int col_w = (interior_w - col_gap) / 2;

	/* Compute right column height to determine dialog height */
	int gauge_spacing = d_gauge_h + d_txt_h + 2 * RESFACTOR;
	int right_col_h = d_elem_h + d_margin + d_txt_h           /* house dropdown + gap for 1st gauge label */
	                 + gauge_spacing * 4                       /* 4 gauges (each: label + gauge + gap) */
	                 + d_options_h;                            /* options checklist */

	/* Left column height */
	int d_scenariolist_h = 60 * RESFACTOR;
	int left_col_h = d_elem_h + d_margin + d_txt_h + d_scenariolist_h;

	/* Difficulty + buttons go below the taller column */
	int cols_h = (right_col_h > left_col_h) ? right_col_h : left_col_h;
	int header_h = d_border + d_txt_h + d_margin + d_txt_h;  /* top border + title + gap + name/side labels */
	int footer_h = d_txt_h + d_slider_h + d_margin           /* difficulty label+slider */
	             + d_elem_h + d_border;                       /* OK/Cancel buttons + bottom border */

	int d_dialog_h = header_h + cols_h + d_margin + footer_h;
	int d_dialog_x = (SeenBuff.Get_Width() - d_dialog_w) / 2;
	int d_dialog_y = (SeenBuff.Get_Height() - d_dialog_h) / 2;

	int col_left_x = d_dialog_x + d_border;
	int col_right_x = col_left_x + col_w + col_gap;

	int row_y = d_dialog_y + header_h;

	/* Name edit */
	int d_name_w = col_w;
	int d_name_h = d_elem_h;
	int d_name_x = col_left_x;
	int d_name_y = row_y;

	/* House dropdown */
	int d_house_w = col_w;
	int d_house_h = d_elem_h;
	int d_house_x = col_right_x;
	int d_house_y = row_y;

	row_y += d_name_h + d_margin + d_txt_h;

	/* Scenario list */
	int d_scenariolist_w = col_w;
	int d_scenariolist_x = col_left_x;
	int d_scenariolist_y = row_y;

	/* Right-side gauges */
	int d_gauge_w = col_w - 30 * RESFACTOR;
	int d_label_w = 30 * RESFACTOR;

	int gauge_x = col_right_x;
	int gauge_y = row_y;

	int d_count_x = gauge_x;
	int d_count_y = gauge_y;
	gauge_y += gauge_spacing;

	int d_level_x = gauge_x;
	int d_level_y = gauge_y;
	gauge_y += gauge_spacing;

	int d_credits_x = gauge_x;
	int d_credits_y = gauge_y;
	gauge_y += gauge_spacing;

	int d_aiplayers_x = gauge_x;
	int d_aiplayers_y = gauge_y;
	gauge_y += gauge_spacing;

	/* Options checklist */
	int d_options_w = col_w;
	int d_options_x = col_right_x;
	int d_options_y = gauge_y;

	/* Difficulty slider — placed below whichever column is taller */
	int d_difficulty_w = d_dialog_w - d_border * 2;
	int left_col_bottom = d_scenariolist_y + d_scenariolist_h;
	int right_col_bottom = d_options_y + d_options_h;
	int d_difficulty_y = ((left_col_bottom > right_col_bottom) ? left_col_bottom : right_col_bottom) + d_margin + d_txt_h;

	/* OK / Cancel buttons */
	int d_btn_w = 60 * RESFACTOR;
	int d_btn_h = d_elem_h;
	int d_ok_x = d_dialog_x + d_dialog_w / 2 - d_btn_w - d_margin;
	int d_cancel_x = d_dialog_x + d_dialog_w / 2 + d_margin;
	int d_btn_y = d_dialog_y + d_dialog_h - d_btn_h - d_margin;

	/* ----------------------------------------------------------------
	   Button IDs
	   ---------------------------------------------------------------- */
	enum {
		BUTTON_NAME = 100,
		BUTTON_HOUSE,
		BUTTON_SCENARIOLIST,
		BUTTON_COUNT,
		BUTTON_LEVEL,
		BUTTON_CREDITS,
		BUTTON_AIPLAYERS,
		BUTTON_OPTIONS,
		BUTTON_DIFFICULTY,
		BUTTON_OK,
		BUTTON_CANCEL,
	};

	/* ----------------------------------------------------------------
	   Init session defaults
	   ---------------------------------------------------------------- */
	static bool first_time = true;
	if (first_time) {
		if (Session.Handle[0] == '\0') {
			strncpy(Session.Handle, "Player", MPLAYER_NAME_MAX - 1);
			Session.Handle[MPLAYER_NAME_MAX - 1] = '\0';
		}
		Session.Options.Credits = Rule.MPDefaultMoney;
		Session.Options.Bases = Rule.IsMPBasesOn;
		Session.Options.Tiberium = Rule.IsMPTiberiumGrow;
		Session.Options.Goodies = Rule.IsMPCrates;
		Session.Options.AIPlayers = 1;
		Special.IsShadowGrow = Rule.IsMPShadowGrow;
		Session.Options.UnitCount =
			(SessionClass::CountMax[Session.Options.Bases] +
			 SessionClass::CountMin[Session.Options.Bases]) / 2;
		first_time = false;
	}

	Session.ColorIdx = Session.PrefColor;

	if (Session.Options.AIPlayers < 1) Session.Options.AIPlayers = 1;
	if (Session.Options.AIPlayers > 7) Session.Options.AIPlayers = 7;

	/* ----------------------------------------------------------------
	   Create widgets
	   ---------------------------------------------------------------- */
	char namebuf[MPLAYER_NAME_MAX] = {};
	strncpy(namebuf, Session.Handle, MPLAYER_NAME_MAX - 1);

	EditClass name_edt(BUTTON_NAME, namebuf, MPLAYER_NAME_MAX,
		TPF_TEXT, d_name_x, d_name_y, d_name_w, d_name_h,
		EditClass::ALPHANUMERIC);

	int house_index = Session.House - HOUSE_SPAIN;
	if (house_index < 0 || house_index > (HOUSE_TURKEY - HOUSE_SPAIN)) house_index = 0;
	int house_count = HOUSE_TURKEY - HOUSE_SPAIN + 1;

	TextButtonClass housebtn(BUTTON_HOUSE,
		Text_String(HouseTypeClass::As_Reference((HousesType)(house_index + HOUSE_SPAIN)).Full_Name()),
		TPF_BUTTON, d_house_x, d_house_y, d_house_w, d_house_h);

	ListClass scenariolist(BUTTON_SCENARIOLIST,
		d_scenariolist_x, d_scenariolist_y,
		d_scenariolist_w, d_scenariolist_h,
		TPF_TEXT,
		MFCD::Retrieve("BTN-UP.SHP"),
		MFCD::Retrieve("BTN-DN.SHP"));

	for (int i = 0; i < Session.Scenarios.Count(); i++) {
		scenariolist.Add_Item(Session.Scenarios[i]->Description());
	}
	Session.Options.ScenarioIndex = 0;

	GaugeClass countgauge(BUTTON_COUNT,
		d_count_x, d_count_y, d_gauge_w, d_gauge_h);
	countgauge.Set_Maximum(
		SessionClass::CountMax[Session.Options.Bases] -
		SessionClass::CountMin[Session.Options.Bases]);
	countgauge.Set_Value(
		Session.Options.UnitCount -
		SessionClass::CountMin[Session.Options.Bases]);

	char staticcountbuff[35];
	StaticButtonClass staticcount(0, "     ", TPF_TEXT,
		d_count_x + d_gauge_w + 3 * RESFACTOR, d_count_y);

	GaugeClass levelgauge(BUTTON_LEVEL,
		d_level_x, d_level_y, d_gauge_w, d_gauge_h);
	levelgauge.Set_Maximum(MPLAYER_BUILD_LEVEL_MAX - 1);
	levelgauge.Set_Value(BuildLevel - 1);

	char staticlevelbuff[35];
	StaticButtonClass staticlevel(0, "     ", TPF_TEXT,
		d_level_x + d_gauge_w + 3 * RESFACTOR, d_level_y);

	GaugeClass creditsgauge(BUTTON_CREDITS,
		d_credits_x, d_credits_y, d_gauge_w, d_gauge_h);
	creditsgauge.Set_Maximum(Rule.MPMaxMoney);
	creditsgauge.Set_Value(Session.Options.Credits);

	char staticcreditsbuff[35];
	StaticButtonClass staticcredits(0, "         ", TPF_TEXT,
		d_credits_x + d_gauge_w + 3 * RESFACTOR, d_credits_y);

	GaugeClass aiplayersgauge(BUTTON_AIPLAYERS,
		d_aiplayers_x, d_aiplayers_y, d_gauge_w, d_gauge_h);
	int maxp = Rule.MaxPlayers - 2;
	aiplayersgauge.Set_Maximum(maxp);
	aiplayersgauge.Set_Value(Session.Options.AIPlayers - 1);

	char staticaibuff[35];
	StaticButtonClass staticai(0, "     ", TPF_TEXT,
		d_aiplayers_x + d_gauge_w + 3 * RESFACTOR, d_aiplayers_y);

	int optiontabs[] = {6, d_options_w - 1};
	CheckListClass optionlist(BUTTON_OPTIONS,
		d_options_x, d_options_y, d_options_w, d_options_h,
		TPF_TEXT,
		MFCD::Retrieve("BTN-UP.SHP"),
		MFCD::Retrieve("BTN-DN.SHP"));
	optionlist.Set_Tabs(optiontabs);
	optionlist.Set_Read_Only(0);
	optionlist.Add_Item(Text_String(TXT_BASES));
	optionlist.Add_Item(Text_String(TXT_ORE_SPREADS));
	optionlist.Add_Item(Text_String(TXT_CRATES));
	optionlist.Add_Item(Text_String(TXT_SHADOW_REGROWS));
	optionlist.Check_Item(0, Session.Options.Bases);
	optionlist.Check_Item(1, Session.Options.Tiberium);
	optionlist.Check_Item(2, Session.Options.Goodies);
	optionlist.Check_Item(3, Special.IsShadowGrow);

	SliderClass difficulty(BUTTON_DIFFICULTY,
		d_dialog_x + d_border, d_difficulty_y,
		d_difficulty_w, d_slider_h, true);
	if (Rule.IsFineDifficulty) {
		difficulty.Set_Maximum(5);
		difficulty.Set_Value(2);
	} else {
		difficulty.Set_Maximum(3);
		difficulty.Set_Value(1);
	}

	TextButtonClass okbtn(BUTTON_OK, TXT_OK, TPF_BUTTON,
		d_ok_x, d_btn_y, d_btn_w, d_btn_h);
	TextButtonClass cancelbtn(BUTTON_CANCEL, TXT_CANCEL, TPF_BUTTON,
		d_cancel_x, d_btn_y, d_btn_w, d_btn_h);

	/* ----------------------------------------------------------------
	   Build command list
	   ---------------------------------------------------------------- */
	GadgetClass *commands = &name_edt;
	housebtn.Add_Tail(*commands);
	scenariolist.Add_Tail(*commands);
	countgauge.Add_Tail(*commands);
	staticcount.Add_Tail(*commands);
	levelgauge.Add_Tail(*commands);
	staticlevel.Add_Tail(*commands);
	creditsgauge.Add_Tail(*commands);
	staticcredits.Add_Tail(*commands);
	aiplayersgauge.Add_Tail(*commands);
	staticai.Add_Tail(*commands);
	optionlist.Add_Tail(*commands);
	difficulty.Add_Tail(*commands);
	okbtn.Add_Tail(*commands);
	cancelbtn.Add_Tail(*commands);

	Set_Logic_Page(SeenBuff);
	Keyboard->Clear();

	/* ----------------------------------------------------------------
	   Main loop
	   ---------------------------------------------------------------- */
	bool process = true;
	bool display = true;
	int rc = 0;

	while (process) {
		Call_Back();

		if (display) {
			Hide_Mouse();
			Load_Title_Page(true);
			CCPalette.Set();
			Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
			Draw_Caption(TXT_SKIRMISH, d_dialog_x, d_dialog_y, d_dialog_w);

			/* Labels for name and house */
			Fancy_Text_Print(TXT_YOUR_NAME,
				d_name_x + (d_name_w / 2), d_name_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_CENTER | TPF_TEXT);
			Fancy_Text_Print(TXT_SIDE_COLON,
				d_house_x + (d_house_w / 2), d_house_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_CENTER | TPF_TEXT);

			/* Labels for the gauges */
			Fancy_Text_Print(Text_String(TXT_COUNT),
				d_count_x, d_count_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT);
			Fancy_Text_Print(Text_String(TXT_LEVEL),
				d_level_x, d_level_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT);
			Fancy_Text_Print(Text_String(TXT_CREDITS_COLON),
				d_credits_x, d_credits_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT);
			Fancy_Text_Print(Text_String(TXT_AI_PLAYERS_COLON),
				d_aiplayers_x, d_aiplayers_y - d_txt_h,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT);
			/* Difficulty labels */
			int d_difflabel_y = d_difficulty_y - d_txt_h;
			Fancy_Text_Print(Text_String(TXT_EASY),
				d_dialog_x + d_border, d_difflabel_y,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT);
			Fancy_Text_Print(Text_String(TXT_HARD),
				d_dialog_x + d_dialog_w - d_border, d_difflabel_y,
				GadgetClass::Get_Color_Scheme(), TBLACK, TPF_TEXT | TPF_RIGHT);

			commands->Flag_List_To_Redraw();
			Show_Mouse();
			display = false;
		}

		/* Update gauge readouts */
		sprintf(staticcountbuff, "%d",
			countgauge.Get_Value() +
			SessionClass::CountMin[Session.Options.Bases]);
		staticcount.Set_Text(staticcountbuff);

		sprintf(staticlevelbuff, "%d", levelgauge.Get_Value() + 1);
		staticlevel.Set_Text(staticlevelbuff);

		sprintf(staticcreditsbuff, "%d", creditsgauge.Get_Value());
		staticcredits.Set_Text(staticcreditsbuff);

		sprintf(staticaibuff, "%d", aiplayersgauge.Get_Value() + 1);
		staticai.Set_Text(staticaibuff);

		KeyNumType input = commands->Input();

		switch (input) {
			case (BUTTON_OK | KN_BUTTON):
			case KN_RETURN:
				rc = true;
				process = false;
				break;

			case (BUTTON_CANCEL | KN_BUTTON):
			case KN_ESC:
				rc = false;
				process = false;
				break;

			case (BUTTON_SCENARIOLIST | KN_BUTTON):
				if (scenariolist.Current_Index() != Session.Options.ScenarioIndex) {
					Session.Options.ScenarioIndex = scenariolist.Current_Index();
				}
				break;

			case (BUTTON_COUNT | KN_BUTTON): {
				int val = countgauge.Get_Value();
				Session.Options.UnitCount = val +
					SessionClass::CountMin[Session.Options.Bases];
				display = true;
				break;
			}

			case (BUTTON_LEVEL | KN_BUTTON): {
				BuildLevel = levelgauge.Get_Value() + 1;
				if (BuildLevel > MPLAYER_BUILD_LEVEL_MAX)
					BuildLevel = MPLAYER_BUILD_LEVEL_MAX;
				display = true;
				break;
			}

			case (BUTTON_CREDITS | KN_BUTTON):
				Session.Options.Credits = creditsgauge.Get_Value();
				display = true;
				break;

			case (BUTTON_AIPLAYERS | KN_BUTTON):
				Session.Options.AIPlayers = aiplayersgauge.Get_Value() + 1;
				display = true;
				break;

			case (BUTTON_OPTIONS | KN_BUTTON):
				Session.Options.Bases = optionlist.Is_Checked(0);
				Session.Options.Tiberium = optionlist.Is_Checked(1);
				Session.Options.Goodies = optionlist.Is_Checked(2);
				Special.IsShadowGrow = optionlist.Is_Checked(3);
				break;

			case (BUTTON_HOUSE | KN_BUTTON):
				house_index = (house_index + 1) % house_count;
				Session.House = (HousesType)(house_index + HOUSE_SPAIN);
				housebtn.Set_Text(Text_String(HouseTypeClass::As_Reference(Session.House).Full_Name()));
				housebtn.Flag_To_Redraw();
				display = true;
				break;

			default:
				break;
		}
	}

	/* ----------------------------------------------------------------
	   Prepare to start the skirmish game
	   ---------------------------------------------------------------- */
	if (rc) {
		/* Grab final widget values */
		Session.Options.ScenarioIndex = scenariolist.Current_Index();
		Session.Options.Bases = optionlist.Is_Checked(0);
		Session.Options.Tiberium = optionlist.Is_Checked(1);
		Session.Options.Goodies = optionlist.Is_Checked(2);
		Special.IsShadowGrow = optionlist.Is_Checked(3);
		Session.Options.Credits = creditsgauge.Get_Value();
		Session.Options.UnitCount = countgauge.Get_Value() +
			SessionClass::CountMin[Session.Options.Bases];
		Session.Options.AIPlayers = aiplayersgauge.Get_Value() + 1;
		BuildLevel = levelgauge.Get_Value() + 1;
		Session.House = (HousesType)(house_index + HOUSE_SPAIN);

		Special.IsTGrowth = Session.Options.Tiberium;
		Rule.IsTGrowth = Session.Options.Tiberium;
		Special.IsTSpread = Session.Options.Tiberium;
		Rule.IsTSpread = Session.Options.Tiberium;

		/* Set up the scenario name */
		Session.NumPlayers = 1;
		Scen.Scenario = Session.Options.ScenarioIndex;
		DBG("Com_Scenario_Dialog OK: index=%d count=%d",
			Session.Options.ScenarioIndex, Session.Scenarios.Count());
		DBG("  filename='%s' desc='%s'",
			Session.Scenarios[Session.Options.ScenarioIndex]->Get_Filename(),
			Session.Scenarios[Session.Options.ScenarioIndex]->Description());
		strcpy(Scen.ScenarioName,
			Session.Scenarios[Session.Options.ScenarioIndex]->Get_Filename());
		DBG("  Scen.ScenarioName='%s'", Scen.ScenarioName);

		/* Save player name */
		strncpy(Session.Handle, namebuf, MPLAYER_NAME_MAX - 1);
		Session.Handle[MPLAYER_NAME_MAX - 1] = '\0';

		/* Clear and re-populate the Players vector */
		for (int i = 0; i < Session.Players.Count(); i++) {
			delete Session.Players[i];
		}
		Session.Players.Clear();
		NodeNameType *who = new NodeNameType;
		strcpy(who->Name, namebuf);
		who->Player.House = Session.House;
		who->Player.Color = Session.ColorIdx;
		who->Player.ProcessTime = -1;
		Session.Players.Add(who);

		/* Set difficulty from slider */
		int diff = difficulty.Get_Value() * (Rule.IsFineDifficulty ? 1 : 2);
		switch (diff) {
			case 0:
				Scen.CDifficulty = DIFF_HARD;
				Scen.Difficulty = DIFF_EASY;
				break;
			case 1:
				Scen.CDifficulty = DIFF_HARD;
				Scen.Difficulty = DIFF_NORMAL;
				break;
			default:
			case 2:
				Scen.CDifficulty = DIFF_NORMAL;
				Scen.Difficulty = DIFF_NORMAL;
				break;
			case 3:
				Scen.CDifficulty = DIFF_EASY;
				Scen.Difficulty = DIFF_NORMAL;
				break;
			case 4:
				Scen.CDifficulty = DIFF_EASY;
				Scen.Difficulty = DIFF_HARD;
				break;
		}

		/* Random seed for the game */
		srand(time(NULL));
		Seed = rand();

		DBG("Skirmish: map=%s ai=%d credits=%d units=%d bases=%d",
			Scen.ScenarioName, Session.Options.AIPlayers,
			Session.Options.Credits, Session.Options.UnitCount,
			Session.Options.Bases);
	}

	return rc;
}

/* ---- IPX classes ---- */
IPXAddressClass::IPXAddressClass() { memset(this, 0, sizeof(*this)); }
IPXAddressClass::IPXAddressClass(unsigned char* net, unsigned char* node) { Set_Address(net, node); }

IPXManagerClass::IPXManagerClass(int, int, int, int, unsigned short, unsigned short) {}
IPXManagerClass::~IPXManagerClass() {}
int IPXManagerClass::Num_Connections() { return 0; }
int IPXManagerClass::Connection_ID(int) { return 0; }
char* IPXManagerClass::Connection_Name(int) { return (char*)""; }
IPXAddressClass* IPXManagerClass::Connection_Address(int) { static IPXAddressClass a; return &a; }
int IPXManagerClass::Delete_Connection(int) { return 0; }
void IPXManagerClass::Set_Socket(unsigned short) {}

/* ---- DDE ---- */
#include "ccdde.h"
DDEServerClass::DDEServerClass() : MPlayerGameInfo(nullptr), MPlayerGameInfoLength(0), IsEnabled(FALSE), LastHeartbeat(0) {}
DDEServerClass::~DDEServerClass() { if (MPlayerGameInfo) free(MPlayerGameInfo); }
void DDEServerClass::Enable(void) { IsEnabled = TRUE; }
void DDEServerClass::Disable(void) { IsEnabled = FALSE; }
int DDEServerClass::Time_Since_Heartbeat(void) { return 0; }
char* DDEServerClass::Get_MPlayer_Game_Info(void) { return MPlayerGameInfo; }
void DDEServerClass::Delete_MPlayer_Game_Info(void) { if (MPlayerGameInfo) { free(MPlayerGameInfo); MPlayerGameInfo = nullptr; MPlayerGameInfoLength = 0; } }
DDEServerClass DDEServer;
BOOL Send_Data_To_DDE_Server(char*, int, int) { return FALSE; }
int Read_Game_Options(char*) { return 0; }

/* ---- IPX additional members ---- */
void IPXAddressClass::Set_Address(unsigned char*, unsigned char*) {}
int IPXManagerClass::Connection_Index(int) { return 0; }
int IPXManagerClass::Send_Private_Message(void*, int, int, int) { return 0; }
int IPXManagerClass::Get_Private_Message(void*, int*, int*) { return 0; }
int IPXManagerClass::Global_Num_Send() { return 0; }
int IPXManagerClass::Global_Num_Receive() { return 0; }
int IPXManagerClass::Private_Num_Send(int) { return 0; }
int IPXManagerClass::Private_Num_Receive(int) { return 0; }
uint32_t IPXManagerClass::Response_Time() { return 0; }
void IPXManagerClass::Reset_Response_Time() {}
void IPXManagerClass::Set_Timing(uint32_t, uint32_t, uint32_t) {}
void IPXManagerClass::Configure_Debug(int, int, int, char**, int, int) {}
void IPXManagerClass::Mono_Debug_Print(int, int) {}
int IPXManagerClass::Service() { return 0; }

/* ---- TcpipManagerClass ---- */
TcpipManagerClass::TcpipManagerClass() {}
TcpipManagerClass::~TcpipManagerClass() {}
void TcpipManagerClass::Close(void) {}
int TcpipManagerClass::Init(void) { return 0; }
int TcpipManagerClass::Read(void*, int) { return 0; }
void TcpipManagerClass::Set_Host_Address(char*) {}
void TcpipManagerClass::Start_Client(void) {}
void TcpipManagerClass::Start_Server(void) {}
TcpipManagerClass Winsock;
