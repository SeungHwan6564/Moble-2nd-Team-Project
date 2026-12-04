#include "pch.h"
#define wmain Int01OriginalChecks
#include "mfc_mega_serial_check.cpp"
#include "work_fixture.h"
#undef wmain
#include "ManufacturingHMIDlg.h"
#include "Dialogs/CMonitoringDlg.h"
#include "Dialogs/CConfigDlg.h"
#include "Dialogs/CJobRecipeDlg.h"
#include "Dialogs/CAdvancedMcuDlg.h"
#include "Dialogs/CManualDlg.h"
#include "Core/CVisionIntegration.h"
#include "EnvironmentMonitoring/CEnvironmentDlg.h"
#include <filesystem>
#include <fstream>
#include <atlimage.h>
namespace fs=std::filesystem;
namespace {
// Destroy HWNDs while the dialog's members are still alive, including on exceptions.
class FixtureWindowLifetime {
    CWnd& window;
public:
    explicit FixtureWindowLifetime(CWnd& value):window(value){}
    ~FixtureWindowLifetime(){if(window.GetSafeHwnd())window.DestroyWindow();}
};
}
class CHmiUiSmokeApp : public CWinApp {
    bool confirmManualFixture=false;
    int failures=0,total=0; std::ofstream log;
    void Observe(bool value,const char* name) {++total;if(!value)++failures;log<<(value?"PASS ":"FAIL ")<<name<<std::endl;}
    void Text(const char* key,const CString& value) {CW2A utf8(value,CP_UTF8);log<<key<<": "<<static_cast<const char*>(utf8)<<std::endl;}
    void FailAt(const wchar_t* phase){
        wchar_t requested[64]{};
        if(GetEnvironmentVariableW(L"MOBLE_UI_TEST_FAIL_AT",requested,64)&&CString(requested)==phase)
            throw std::runtime_error("INJECTED_UI_FAILURE");
    }
    template<class Predicate>void WaitForInspection(Predicate ready,const char* name){
        // Saved-image inference may take longer under parallel diagnostic load.
        // This changes only the harness wait; the adapter's 25s deadline remains active.
        const auto until=GetTickCount64()+30000;
        do{if(ready())return;std::this_thread::sleep_for(std::chrono::milliseconds(2));}while(GetTickCount64()<until);
        throw std::runtime_error(name);
    }
    void Capture(CWnd& window,const wchar_t* name){
        CRect rect;window.GetClientRect(rect);CImage image;image.Create(rect.Width(),rect.Height(),32);
        HDC dc=image.GetDC();window.ShowWindow(SW_SHOWNOACTIVATE);window.UpdateWindow();
        ::PrintWindow(window.GetSafeHwnd(),dc,PW_CLIENTONLY);window.ShowWindow(SW_HIDE);image.ReleaseDC();
        fs::path path=fs::current_path()/L"build/verification"/name;Observe(SUCCEEDED(image.Save(path.c_str())),"hidden_UI_snapshot_saved");
    }
    void ManualUi(CWnd& owner){
        CDataManager data;data.SetSerialLink(true,1);auto& s=data.machine;
        s.fresh=s.preparationComplete=s.mainPwmKnown=s.auxKnown=s.auxReady=true;
        s.externalSessionConfirmed=s.sessionWritten=s.sessionEcho=true;
        s.requestedSession=s.mcuSession=L"MANUAL_UI";s.reportedMcuState=s.state=L"IDLE";s.mode=L"BENCH";
        s.mainConveyor=s.subConveyor=L"STOP";s.linkPhase=L"NONE";
        CCommandManager commands(data);std::vector<CString> writes;
        commands.SetSerialSender([&](const CString& line){writes.push_back(line);return true;});
        CManualDlg manual(data,commands,&owner);Check(manual.Create(IDD_MANUAL_DLG,&owner),"manual UI fixture Create");
        manual.MoveWindow(0,0,1008,310);manual.ShowWindow(SW_HIDE);manual.Refresh();
        Observe(!manual.GetDlgItem(2162)->IsWindowEnabled(),"old_firmware_manual_controls_disabled");
        data.ApplyMegaMessage(ParseMegaBenchLine("MANUAL_STATUS V=1 SESSION=MANUAL_UI TOKEN=0 ACTIVE=0 KIND=IDLE RESULT=READY S1=180 S2=0 S3=5 MAX_MS=5000"),1,GetTickCount64());
        manual.Refresh();Observe(!manual.GetDlgItem(2162)->IsWindowEnabled(),"manual_requires_explicit_operator_confirmation");
        confirmManualFixture=true;
        manual.SendMessage(WM_COMMAND,MAKEWPARAM(2160,BN_CLICKED));
        confirmManualFixture=false;
        Observe(writes.size()==1&&writes[0]==L"MODE BENCH","manual_mode_request_not_a_motion");
        commands.ObserveSerialEvent({SerialEvent::Kind::Written,1,1,"MODE BENCH"});
        s.preparationComplete=true;commands.ObserveSerialEvent({SerialEvent::Kind::Line,1,2,"MODE=BENCH"});
        manual.Refresh();
        const auto beforeManual=writes.size();
        for(unsigned id:{2162u,2164u,2165u,2167u,2168u,2169u,2180u,2191u})
            Observe(manual.GetDlgItem(id)->IsWindowEnabled(),"compatible_firmware_confirmed_real_manual_control_enabled");
        manual.SetDlgItemText(2171,L"0");manual.SendMessage(WM_COMMAND,MAKEWPARAM(2162,BN_CLICKED));
        Observe(writes.size()==beforeManual,"invalid_manual_duration_never_queued");
        manual.SetDlgItemText(2171,L"300");manual.SendMessage(WM_COMMAND,MAKEWPARAM(2162,BN_CLICKED));
        Observe(writes.size()==beforeManual+2&&writes[beforeManual]==L"PING MANUAL_UI"&&writes[beforeManual+1].Find(L" MAIN 128 300")>0,"UI_queues_real_typed_manual_and_PING");
        Observe(!manual.GetDlgItem(2164)->IsWindowEnabled()&&manual.GetDlgItem(2163)->IsWindowEnabled(),"manual_pending_blocks_more_moves_but_not_STOP");
        manual.SendMessage(WM_COMMAND,MAKEWPARAM(2163,BN_CLICKED));
        Observe(writes.back()==L"!"&&s.stopRequested,"manual_STOP_uses_existing_priority_path");
        owner.ShowWindow(SW_SHOWNOACTIVATE);
        Capture(manual,L"ui-manual.png");owner.ShowWindow(SW_HIDE);
        manual.DestroyWindow();commands.SetSerialSender({});
    }
    void EnvironmentUi(CWnd& owner){
        CDataManager data;data.SetSerialLink(true,1);
        data.ApplyEnvironmentLine("ENV_READY,DHT11,MEGA_INTEGRATED,115200",GetTickCount64());
        data.ApplyEnvironmentLine("ENV,1,1,2000,25.8,40.0,NORMAL,0,1",GetTickCount64());
        auto& s=data.machine;s.fresh=s.preparationComplete=s.mainPwmKnown=s.auxKnown=s.auxReady=true;
        s.reportedMcuState=s.state=L"IDLE";s.mode=L"BENCH";
        s.mainConveyor=s.subConveyor=L"STOP";s.linkPhase=L"NONE";
        CCommandManager commands(data);std::vector<CString> writes;
        commands.SetSerialSender([&](const CString& line){writes.push_back(line);return true;});
        CEnvironmentDlg environment(data,commands,&owner);
        Check(environment.Create(IDD_ENVIRONMENT_DLG,&owner),"environment UI fixture Create");
        environment.ShowWindow(SW_HIDE);environment.Refresh();
        Observe(environment.GetDlgItem(2757)->IsWindowEnabled()&&!environment.GetDlgItem(2761),"one_environment_save_button_replaces_preview_and_apply_split");
        s.mode=L"LIVE";s.reportedMcuState=s.state=L"WAIT_SIDE_RESULT";s.mcuPassage=9;s.inspectionBusy=true;environment.Refresh();
        Observe(environment.GetDlgItem(2757)->IsWindowEnabled(),"environment_save_enabled_during_live_inspection");
        environment.SetDlgItemText(2753,L"30.0");
        environment.SendMessage(WM_COMMAND,MAKEWPARAM(2757,BN_CLICKED));
        Observe(writes.size()==1&&writes[0]==L"ENV_SET,30.0,65.0,35.0,80.0","environment_UI_queues_existing_strict_ENV_SET_command");
        Observe(commands.IsPending()&&!data.environmentAwaitingAck,"UI_apply_queue_is_not_MCU_success");
        commands.ObserveSerialEvent({SerialEvent::Kind::Line,1,1,"ENV_ACK,SET,30.0,65.0,35.0,80.0"});
        Observe(commands.IsPending(),"UI_prewrite_ACK_cannot_complete_environment_apply");
        commands.ObserveSerialEvent({SerialEvent::Kind::Written,1,2,"ENV_SET,30.0,65.0,35.0,80.0"});
        environment.Refresh();Observe(data.environmentAwaitingAck&&!environment.GetDlgItem(2757)->IsWindowEnabled(),"UI_written_ENV_waits_for_ACK_and_blocks_duplicates");
        commands.ObserveSerialEvent({SerialEvent::Kind::Line,1,3,"ENV_ACK,SET,31.0,65.0,35.0,80.0"});
        Observe(commands.IsPending(),"UI_mismatched_ENV_ACK_never_confirms_apply");
        commands.ObserveSerialEvent({SerialEvent::Kind::Line,1,4,"ENV_ACK,SET,30.0,65.0,35.0,80.0"});
        environment.Refresh();CString notice;environment.GetDlgItemText(2760,notice);
        Observe(!commands.IsPending()&&commands.Last().phase==L"REPORT_RECEIVED"&&notice==data.environmentApplyNotice,"UI_matching_ENV_ACK_publishes_actual_confirmation");
        CString applied;environment.GetDlgItemText(2707,applied);
        Observe(data.environmentThresholdsConfirmed&&applied.Find(L"30.0")>=0&&applied.Find(L"65.0")>=0,"UI_displays_exact_confirmed_values_separately_from_editors");
        s.estopSupported=s.estopKnown=s.estopOpen=true;s.estopTick=GetTickCount64();environment.Refresh();
        Observe(environment.GetDlgItem(2757)->IsWindowEnabled()&&writes.size()==1,"UI_environment_setting_is_independent_from_NC_motion_interlock");
        data.ApplyEnvironmentLine("ENV_READY,DHT11,MEGA_INTEGRATED,115200",GetTickCount64());environment.Refresh();
        environment.GetDlgItemText(2707,applied);environment.GetDlgItemText(2760,notice);
        Observe(!data.environmentThresholdsConfirmed&&applied.Find(L"미확인")>=0&&!environment.GetDlgItem(2757)->IsWindowEnabled()&&writes.size()==1,
            "UI_reboot_invalidates_applied_values_waits_for_ENV_and_never_auto_resends");
        environment.DestroyWindow();commands.SetSerialSender({});
    }
    void ContinuousUi(CManufacturingHMIDlg& dialog){
        auto& data=dialog.m_data;auto& s=data.machine;std::vector<CString> writes;
        dialog.m_commands.SetSerialSender([&](const CString& line){writes.push_back(line);return true;});
        data.SetSerialLink(true,7);BindFixtureSession(data,"CONT_UI",GetTickCount64());
        Apply(data,"STATUS STATE=WAIT_PRODUCT MODE=LIVE SESSION=CONT_UI PASSAGE=0 REQUEST=0",GetTickCount64());
        Apply(data,"MAIN_PWM=128 PWM_SETTING=128 INPUT_ALLOWED=1 REASON=RUN LOG_DROPPED=0",GetTickCount64());
        Apply(data,"RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=1 PHASE=WAIT_PRODUCT SESSION=CONT_UI PASSAGE=0",GetTickCount64());
        auto* config=static_cast<CConfigDlg*>(dialog.m_pages[1].get());
        auto* page=static_cast<CMonitoringDlg*>(dialog.m_pages[0].get());
        config->Refresh();page->Refresh();CString state;page->GetDlgItemText(CMonitoringDlg::ReadinessReason,state);
        Observe(data.ContinuousRunFresh(GetTickCount64())&&state.Find(L"투입 가능")>=0,"continuous_wait_displays_actual_MCU_input_permission");
        Observe(!(config->GetDlgItem(2492)->GetStyle()&WS_VISIBLE)&&!(page->GetDlgItem(2181)->GetStyle()&WS_VISIBLE),"continuous_firmware_removes_per_cycle_next_click_from_general_UI");
        Observe(!(config->GetDlgItem(2493)->GetStyle()&WS_VISIBLE)&&!(page->GetDlgItem(2182)->GetStyle()&WS_VISIBLE),"continuous_general_UI_uses_prepare_for_recovery");
        Observe(!config->GetDlgItem(2491)->IsWindowEnabled()&&!dialog.m_commands.CanSubmit(L"AUTO_START"),"running_UI_disallows_duplicate_prepare_and_START");
        Apply(data,"STATE=RUN_AUX_FINISH_WAIT SESSION=CONT_UI PASSAGE=1 MOTOR_PWM=128",GetTickCount64());
        Apply(data,"RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=AUX_FINISH_WAIT SESSION=CONT_UI PASSAGE=1",GetTickCount64());
        config->Refresh();page->Refresh();page->GetDlgItemText(CMonitoringDlg::ReadinessReason,state);
        Observe(state.Find(L"보조 배출 중")>=0&&state.Find(L"메인 운전 유지")>=0&&state.Find(L"투입 대기")>=0,"auxiliary_completion_wait_keeps_main_running_with_no_next_product_prompt");
        Observe(page->m_flow.ActiveStep()==4,"continuous_auxiliary_wait_remains_in_sorting_stage");
        dialog.SwitchPage(0);Capture(dialog,L"ui-continuous.png");
        Apply(data,"STATE=RUN_SENSOR_CLEAR_WAIT SESSION=CONT_UI PASSAGE=1 MOTOR_PWM=128",GetTickCount64());
        Apply(data,"RUN_STATUS V=1 ENABLED=1 INPUT_ALLOWED=0 PHASE=SENSOR_CLEAR_WAIT SESSION=CONT_UI PASSAGE=1",GetTickCount64());
        page->Refresh();page->GetDlgItemText(CMonitoringDlg::ReadinessReason,state);
        Observe(state.Find(L"자동 허용")>=0&&state.Find(L"회차 마무리")>=0,"sensor_settle_wait_is_not_a_false_input_permission");
        data.MarkSerialStopRequested();Apply(data,"STATE=STOPPED SESSION=CONT_UI PASSAGE=1 MOTOR_PWM=0",GetTickCount64());
        Apply(data,"RUN_STATUS V=1 ENABLED=0 INPUT_ALLOWED=0 PHASE=IDLE SESSION=CONT_UI PASSAGE=1",GetTickCount64());
        page->Refresh();page->GetDlgItemText(CMonitoringDlg::ReadinessReason,state);
        Observe(!s.continuousEnabled&&state.Find(L"투입 가능")<0,"STOP_immediately_removes_continuous_input_prompt");
        Observe(writes.empty(),"continuous_state_refresh_never_issues_next_START_CLEAR_or_VERIFYEMPTY");
        dialog.m_commands.SetSerialSender({});data.SetSerialLink(false,7);s.stopRequested=false;s.state=L"UNKNOWN";
    }
    void WorkApiUi(const CString& base){
        Check(base.Left(17)==L"http://127.0.0.1:","hidden work UI requires isolated API");
        CManufacturingHMIDlg dialog(nullptr,true);m_pMainWnd=&dialog;Check(dialog.Create(CManufacturingHMIDlg::IDD),"hidden work UI Create");
        dialog.ShowWindow(SW_HIDE);auto& data=dialog.m_data;
        data.LoadLocalWorkRecipes((fs::current_path()/"integration/pc/config/work_recipes.ini").c_str());
        auto* config=static_cast<CConfigDlg*>(dialog.m_pages[1].get());config->SetDlgItemText(2407,base);
        CJobRecipeDlg job(data,&dialog);job.Open(false);
        Observe(!dialog.IsWindowVisible()&&!job.IsWindowVisible(),"work_UI_stays_hidden");
        Observe(!job.GetDlgItem(CJobRecipeDlg::Start)->IsWindowEnabled(),"work_start_disabled_before_server_query");
        config->SendMessage(WM_COMMAND,MAKEWPARAM(2410,BN_CLICKED),reinterpret_cast<LPARAM>(config->GetDlgItem(2410)->GetSafeHwnd()));
        Wait([&]{config->PumpSerial();return data.work.fresh&&data.work.server.id==0;},"actual empty work API -> existing UI");
        job.SetDlgItemText(CJobRecipeDlg::JobId,L"FINAL025 hidden UI work");
        auto* recipes=static_cast<CComboBox*>(job.GetDlgItem(CJobRecipeDlg::Recipe));Check(recipes->GetCount()>1,"explicit recipe catalog in UI");
        recipes->SetCurSel(1);job.SendMessage(WM_COMMAND,MAKEWPARAM(CJobRecipeDlg::Recipe,CBN_SELENDOK),reinterpret_cast<LPARAM>(recipes->GetSafeHwnd()));job.Refresh();
        Text("work_mutation_blocked_reason",data.WorkMutationBlockedReason());
        Observe(job.GetDlgItem(CJobRecipeDlg::Start)->IsWindowEnabled(),"existing_work_start_enabled_for_valid_local_choice");
        job.SendMessage(WM_COMMAND,MAKEWPARAM(CJobRecipeDlg::Save,BN_CLICKED),reinterpret_cast<LPARAM>(job.GetDlgItem(CJobRecipeDlg::Save)->GetSafeHwnd()));
        Observe(data.operations.HasDraft()&&data.work.server.id==0,"local_draft_does_not_forge_server_ID");
        job.SendMessage(WM_COMMAND,MAKEWPARAM(CJobRecipeDlg::Start,BN_CLICKED),reinterpret_cast<LPARAM>(job.GetDlgItem(CJobRecipeDlg::Start)->GetSafeHwnd()));
        Observe(data.work.pending&&data.work.server.id==0,"POST_queue_not_server_acceptance");
        Wait([&]{config->PumpSerial();return data.work.fresh&&data.work.server.id>0&&data.job.active;},"actual UI start -> returned work ID");
        const int id=data.work.server.id;job.Refresh();CString shown;job.GetDlgItemText(CJobRecipeDlg::Current,shown);CString number;number.Format(L"%d",id);
        Observe(shown.Find(number)>=0&&shown.Find(L"RUNNING")>=0,"server_ID_and_status_in_existing_work_panel");
        Observe(data.job.productType==L"MIXED"&&data.job.recipeId==L"MIXED_AUTO","mixed_scope_default_and_recipe_correspondence_applied");
        Observe(!data.machine.connected&&!data.machine.externalSessionConfirmed&&!data.StartBlockedReason().IsEmpty(),"API_work_does_not_prepare_or_start_MCU");
        Observe(!job.GetDlgItem(CJobRecipeDlg::Product)->IsWindowEnabled(),"active_work_locks_local_draft");
        Check(data.workRequest(L"FINISH",L"",L"",id),"actual MFC work finish callback");
        Wait([&]{config->PumpSerial();return !data.work.pending&&!data.job.active;},"actual finish response -> inactive work");
        Observe(!data.job.active&&!data.StartBlockedReason().IsEmpty(),"finished_work_blocks_start");
        fs::create_directories("build/pc-fixtures");std::ofstream("build/pc-fixtures/final025-ui-work-id.txt")<<id;
        job.DestroyWindow();dialog.DestroyWindow();m_pMainWnd=nullptr;
    }
public:
    int DoMessageBox(LPCTSTR prompt,UINT type,UINT id) override {
        if(confirmManualFixture)return IDYES;
        return CWinApp::DoMessageBox(prompt,type,id);
    }
    BOOL InitInstance() override {
        INITCOMMONCONTROLSEX c{sizeof(c),ICC_WIN95_CLASSES|ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&c);CWinApp::InitInstance();AfxEnableControlContainer();
        fs::create_directories("build/verification");
        wchar_t workApi[2048]{};const bool workOnly=GetEnvironmentVariableW(L"MOBLE_TEST_WORK_API",workApi,2048)>0;
        log.open(workOnly?"build/verification/final025-ui-work-results.txt":"build/verification/ui-compatibility-results.txt",std::ios::binary);
        SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
        if(workOnly){try{WorkApiUi(workApi);}catch(const std::exception& e){++failures;log<<"HARNESS_ERROR "<<e.what()<<std::endl;}
            log<<"SUMMARY work_UI_checks="<<total<<" failures="<<failures<<"; isolated actual HTTP / hidden UI / no COM"<<std::endl;log.close();return FALSE;}
        try {
            Observe(Int01OriginalChecks()==0,"original_94_memory_serial_regressions");
            CManufacturingHMIDlg dialog(nullptr,true);m_pMainWnd=&dialog;
            Check(dialog.Create(CManufacturingHMIDlg::IDD),"hidden MFC Create");dialog.ShowWindow(SW_HIDE);
            FixtureWindowLifetime dialogWindow(dialog);
            Observe(!dialog.IsWindowVisible(),"hidden_UI_only");
            auto* configuration=dialog.m_pages[1].get();
            Observe(configuration->GetDlgItem(2491)&&configuration->GetDlgItem(2493),"grouped_operator_actions_in_config");
            Observe(!configuration->GetDlgItem(2491)->IsWindowEnabled(),"prepare_disabled_without_actual_link");
            Observe(!configuration->GetDlgItem(2492)->IsWindowEnabled(),"next_disabled_without_completed_passage");
            Observe(!configuration->GetDlgItem(2493)->IsWindowEnabled(),"recover_disabled_without_STOP_FAULT");
            CAdvancedMcuDlg advanced(dialog.m_data,dialog.m_commands,configuration);advanced.Open(false);
            Observe(!advanced.IsWindowVisible(),"advanced_modeless_hidden_fixture");
            for(unsigned id=2480;id<=2487;++id)Observe(advanced.GetDlgItem(id)&&!advanced.GetDlgItem(id)->IsWindowEnabled(),"individual_MCU_command_retained_and_gated");
            CString advancedText;advanced.GetDlgItemText(2490,advancedText);
            Observe(advancedText.Find(L"ESTOP")>=0&&advancedText.Find(L"입력 미수신/미지원")>=0&&
                advancedText.Find(L"정상이라고 판정하지 않음")>=0,"ESTOP_unknown_is_explicit");
            Observe(dialog.m_pages.size()==3&&dialog.GetDlgItem(IDC_NAV_ENVIRONMENT),"ZIP_environment_menu_retained");
            auto* environment=dialog.m_pages[2].get();
            Observe(environment->GetDlgItem(2750)&&environment->GetDlgItem(2751),"ZIP_two_graphs_retained");
            Observe(environment->GetDlgItem(2758)&&environment->GetDlgItem(2759),"ZIP_CSV_exports_retained");
            Observe(environment->GetDlgItem(2757)&&!environment->GetDlgItem(2757)->IsWindowEnabled()&&!environment->GetDlgItem(2761),"ENV_save_unlinked_disabled_and_old_apply_button_removed");
            Observe(dialog.m_qualityDialog!=nullptr,"ZIP_quality_notice_dialog_retained");
            Capture(advanced,L"ui-advanced.png");advanced.DestroyWindow();
            ManualUi(dialog);
            EnvironmentUi(dialog);
            ContinuousUi(dialog);
            auto* cfg=static_cast<CConfigDlg*>(configuration);
            auto* browse=static_cast<CMonitoringDlg*>(dialog.m_pages[0].get());
            CString browsePath,browseError;
            Observe(browse->GetDlgItem(2690)&&browse->GetDlgItem(2691)&&browse->GetDlgItem(2692)&&browse->GetDlgItem(2698),"latest_UI_DB_query_and_current_inspection_choices_retained");
            Observe(CMonitoringDlg::PassagePath(L"2",browsePath,browseError)&&browsePath==L"/api/v1/mfc/inspections/2","specific_DB_query_maps_to_existing_reader");
            Observe(!CMonitoringDlg::PassagePath(L"0",browsePath,browseError),"DB_query_rejects_nonpositive_ID");
            Observe(cfg->RequestedPassage()==0,"connection_health_does_not_select_arbitrary_history");
            for(int index=0;index<3;++index){dialog.SwitchPage(index);Capture(dialog,index==0?L"ui-operation.png":index==1?L"ui-settings.png":L"ui-environment.png");}
            dialog.SwitchPage(0);
            for(const CSize size:{CSize(1280,800),CSize(1600,900)}){
                dialog.SetWindowPos(nullptr,0,0,size.cx,size.cy,SWP_NOMOVE|SWP_NOZORDER);
                for(int index=0;index<3;++index){dialog.SwitchPage(index);CWnd* page=dialog.m_pages[index].get();CRect bounds;page->GetClientRect(bounds);
                    page->SendMessage(WM_VSCROLL,SB_BOTTOM);
                    for(unsigned id:index==0?std::initializer_list<unsigned>{2180,2181,2182}:index==1?std::initializer_list<unsigned>{2491,2492,2493,2494}:std::initializer_list<unsigned>{2757,2758,2759}){
                        CRect control;page->GetDlgItem(id)->GetWindowRect(control);page->ScreenToClient(control);
                        Observe(bounds.PtInRect(control.TopLeft())&&control.bottom<=bounds.bottom&&control.right<=bounds.right,"operator_controls_reachable_with_scroll_at_minimum_and_normal_window");
                    }
                    page->SendMessage(WM_VSCROLL,SB_TOP);
                }
            }
            dialog.SwitchPage(0);
            CJobRecipeDlg jobPreview(dialog.m_data,&dialog);jobPreview.Open(false);Capture(jobPreview,L"ui-work-recipe.png");jobPreview.DestroyWindow();

            auto root=fs::current_path();fs::create_directories(root/"build/pc-fixtures");
            auto ini=root/"build/pc-fixtures/merge-ui.ini";
            {std::ofstream f(ini);f<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()
                <<"\nMode=files\nModelConfig=integration/pc/config/yolo.yml\nWorkOrderId=0\nApiEnabled=0"
                <<"\nTopFile=vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg\n";}
            SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
            auto channel=std::make_unique<MemoryChannel>();auto* memory=channel.get();CSerialManager serial(std::move(channel));
            Check(serial.Connect(L"MEMORY",115200),"memory-only UI fixture link");auto& data=dialog.m_data;
            data.SetSerialLink(true,serial.Generation());auto now=GetTickCount64();
            BindFixtureSession(data,"PC_FIXTURE",now);
            Apply(data,"STATUS STATE=WAIT_TOP_RESULT MODE=BENCH SESSION=PC_FIXTURE PASSAGE=1 REQUEST=1",now);
            Apply(data,"INSPECT SESSION=PC_FIXTURE PASSAGE=1 REQUEST=1 VIEW=TOP PRODUCT=UNKNOWN",now);
            dialog.PumpInspection();
            auto pipeline=std::make_unique<CVisionIntegration>(data,serial);
            BindMockWork(data,root,L"CAMERA_MODULE");
            WaitForInspection([&]{data.work.receivedTick=GetTickCount64();pipeline->Pump();return data.liveVision&&data.liveVision->executionStatus==L"COMPLETED";},"actual saved TOP result");
            Wait([&]{return memory->Last()=="TOP_RESULT PC_FIXTURE 1 1 CAMERA_MODULE PASS\n";},"TOP memory send");
            Observe(data.liveVision->finalJudgment==L"PASS","integrated_actual_TOP_PASS");
            Observe(data.pcInspectionOwner,"integrated_owner_active");
            std::atomic<int> duplicateCalls{0};
            dialog.SetInspectionHandler([&](const MegaRequestContext&,const InspectionCancellation&){
                ++duplicateCalls;return ApiInspectionSnapshot();});
            for(int i=0;i<5;++i)dialog.PumpInspection();
            Observe(duplicateCalls==0,"second_inspection_handler_not_executed");
            Observe(!data.apiInspection,"current_result_separate_from_DB_history");
            dialog.PumpInspection();
            auto* page=static_cast<CMonitoringDlg*>(dialog.m_pages[0].get());page->Refresh();
            CString title,state,execution;page->GetDlgItemText(CMonitoringDlg::InspectionTitle,title);
            page->GetDlgItemText(CMonitoringDlg::CameraStateFirst,state);page->GetDlgItemText(CMonitoringDlg::InspectionNote,execution);
            Text("integrated_id",data.liveVision->inspectionId);Text("displayed_id",title);Text("displayed_TOP",state);Text("displayed_execution",execution);
            Observe(title.Find(data.liveVision->inspectionId)>=0,"UI_displays_integrated_result_identity");
            Observe(state==ApiCameraStatusLabel(L"PASS"),"UI_displays_integrated_TOP_PASS");
            Observe(data.currentInspection.phase==L"COMPLETED","UI_execution_agrees_with_completed_integration");
            auto* image=static_cast<CHmiApiImage*>(page->GetDlgItem(CMonitoringDlg::TopImage));
            Observe(image&&image->HasLoadedImage(),"current_TOP_image_decoded_without_DB_URL");
            Observe(data.currentInspection.context.passage==1&&data.currentInspection.context.request==1,"current_result_context_matches_request");
            CInspectionWorker uncertain;
            uncertain.SetHandler([](const MegaRequestContext&,const InspectionCancellation&){
                ApiInspectionSnapshot r;r.dataSource=L"LOCAL_INSPECTION";r.componentType=L"UNKNOWN";r.executionStatus=L"COMPLETED";
                r.finalJudgment=L"HOLD";r.cameras[0].status=L"HOLD";return r;});
            Wait([&]{uncertain.Pump(data.machine);return uncertain.State().phase==L"ERROR"||uncertain.State().phase==L"COMPLETED";},"UNKNOWN/HOLD contract");
            Text("UNKNOWN_HOLD_phase",uncertain.State().phase);
            Observe(uncertain.State().inspection&&uncertain.State().inspection->finalJudgment==L"HOLD","UNKNOWN_preserves_explicit_HOLD");
            Observe(uncertain.State().inspection&&uncertain.State().inspection->cameras[1].status==L"PENDING","UNKNOWN_does_not_invent_side_NOT_REQUIRED");
            CInspectionWorker invalidUnknown;
            invalidUnknown.SetHandler([](const MegaRequestContext&,const InspectionCancellation&){
                ApiInspectionSnapshot r;r.componentType=L"UNKNOWN";r.executionStatus=L"COMPLETED";
                r.finalJudgment=L"HOLD";r.cameras[0].status=L"PASS";return r;});
            Wait([&]{invalidUnknown.Pump(data.machine);return invalidUnknown.State().phase==L"ERROR";},"reject UNKNOWN TOP PASS");
            Observe(invalidUnknown.State().inspection->executionStatus==L"FAULT","inconsistent_UNKNOWN_result_still_rejected");
            Observe(uncertain.State().inspection&&uncertain.State().inspection->executionStatus!=L"FAULT","quality_UNKNOWN_HOLD_not_execution_FAULT");
            dialog.m_commands.SetSerialSender([&](const CString& line){return serial.SendLine(line);});
            dialog.OnStop();pipeline->Pump();Wait([&]{return memory->Last()=="!\n";},"MFC STOP -> memory");
            Observe(data.machine.stopRequested,"MFC_STOP_latched");
            Observe(!data.currentInspection.hasContext&&data.liveVisionStale,"STOP_invalidates_both_result_models");
            auto count=memory->Writes();for(int i=0;i<20;++i)pipeline->Pump();Observe(memory->Writes()==count,"STOP_no_restart_or_result_resend");
            dialog.m_commands.SetSerialSender({});serial.Disconnect();pipeline->Cancel();
            OperatorJobDraft draft;draft.jobId=L"MEMORY_CHECK";draft.productType=L"CAMERA_MODULE";CString reason,old=data.job.jobId;
            Observe(data.operations.SaveDraft(draft,false,reason),"latest_local_draft_retained");Observe(data.job.jobId==old,"draft_does_not_replace_actual_job");
            CameraFrameSnapshot frame;frame.channel=L"TOP";frame.sequence=1;frame.receivedTick=GetTickCount64();frame.connected=true;
            frame.encodedImage=data.liveVision->cameras[0].imageBytes;
            Observe(dialog.m_liveFrames->Publish(frame),"latest_frame_inbox_retained");Observe(dialog.m_liveFrames->DrainTo(data)==1,"latest_frame_handoff_retained");
            Observe(data.CameraFresh(L"TOP",GetTickCount64()),"frame_freshness_retained");
            pipeline.reset();Observe(!data.pcInspectionOwner,"owner_released_on_adapter_destruction");
            {std::ofstream f(ini);f<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()
                <<"\nMode=files\nModelConfig=integration/pc/config/yolo.yml\nWorkOrderId=0\nApiEnabled=0"
                <<"\nTopFile=vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg"
                <<"\nLeftFile=build/pc-fixtures/left.png\nRightFile=build/pc-fixtures/right.png\n";}
            Check(serial.Connect(L"MEMORY",115200),"STOP reconnect memory");data.SetSerialLink(true,serial.Generation());
            Observe(data.machine.stopRequested,"STOP_latch_retained_after_reconnect");serial.Disconnect();
            dialog.DestroyWindow();m_pMainWnd=nullptr;SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
            // Separate fresh app fixture: reconnect alone must never clear STOP.
            CManufacturingHMIDlg mcpDialog(nullptr,true);m_pMainWnd=&mcpDialog;
            Check(mcpDialog.Create(CManufacturingHMIDlg::IDD),"fresh hidden MCP dialog");mcpDialog.ShowWindow(SW_HIDE);
            FixtureWindowLifetime mcpWindow(mcpDialog);
            SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());auto& mcpData=mcpDialog.m_data;
            auto freshChannel=std::make_unique<MemoryChannel>();auto* freshMemory=freshChannel.get();
            CSerialManager freshSerial(std::move(freshChannel));
            Check(freshSerial.Connect(L"MEMORY",115200),"fresh MCP memory fixture");mcpData.SetSerialLink(true,freshSerial.Generation());BindFixtureSession(mcpData,"MCP_FIXTURE",GetTickCount64());
            Apply(mcpData,"STATUS STATE=WAIT_TOP_RESULT MODE=BENCH SESSION=MCP_FIXTURE PASSAGE=2 REQUEST=3",GetTickCount64());
            Apply(mcpData,"INSPECT SESSION=MCP_FIXTURE PASSAGE=2 REQUEST=3 VIEW=TOP PRODUCT=UNKNOWN",GetTickCount64());
            // This adapter must be destroyed before freshSerial and mcpDialog,
            // including when inference/decoding assertions throw. Reusing the
            // earlier fixture's unique_ptr violated that order on exception unwind.
            auto mcpPipeline=std::make_unique<CVisionIntegration>(mcpData,freshSerial);
            BindMockWork(mcpData,root,L"MCP3008");
            mcpPipeline->Pump();FailAt(L"MCP_TOP_PENDING");
            WaitForInspection([&]{mcpData.work.receivedTick=GetTickCount64();mcpPipeline->Pump();mcpDialog.PumpInspection();return mcpData.currentInspection.phase==L"COMPLETED";},"MCP TOP completion");
            Observe(mcpData.currentInspection.inspection->componentType==L"MCP3008","new_passage_product_replaced");
            Observe(mcpData.currentInspection.inspection->executionStatus==L"PENDING"&&mcpData.currentInspection.inspection->finalJudgment.IsEmpty(),"MCP_TOP_not_final_PASS");
            Observe(mcpData.currentInspection.inspection->cameras[1].status==L"PENDING","MCP_side_wait_not_camera_NOT_REQUIRED");
            Apply(mcpData,"STATUS STATE=WAIT_SIDE_RESULT MODE=BENCH SESSION=MCP_FIXTURE PASSAGE=2 REQUEST=4",GetTickCount64());
            Apply(mcpData,"INSPECT SESSION=MCP_FIXTURE PASSAGE=2 REQUEST=4 VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008",GetTickCount64());
            mcpPipeline->Pump();FailAt(L"MCP_SIDE_PENDING");
            WaitForInspection([&]{mcpData.work.receivedTick=GetTickCount64();mcpPipeline->Pump();mcpDialog.PumpInspection();return mcpData.currentInspection.context.request==4&&mcpData.currentInspection.phase==L"COMPLETED";},"MCP SIDE completion");
            auto* mcpPage=static_cast<CMonitoringDlg*>(mcpDialog.m_pages[0].get());mcpPage->Refresh();mcpPage->GetDlgItemText(CMonitoringDlg::InspectionTitle,title);
            Observe(title.Find(mcpData.currentInspection.inspection->inspectionId)>=0,"MCP_SIDE_UI_same_inspection_identity");
            Observe(mcpData.currentInspection.inspection->cameras[0].status==L"PASS","MCP_SIDE_retains_TOP_PASS");
            Observe(mcpData.currentInspection.inspection->cameras[1].status==L"HOLD"&&mcpData.currentInspection.inspection->finalJudgment==L"HOLD","insufficient_SIDE_evidence_is_quality_HOLD");
            for(UINT id:{CMonitoringDlg::TopImage,CMonitoringDlg::LeftImage,CMonitoringDlg::RightImage}){
                auto* shown=static_cast<CHmiApiImage*>(mcpPage->GetDlgItem(id));Observe(shown&&shown->HasLoadedImage(),"MCP_channel_image_decoded");}
            Observe(!mcpData.apiInspection,"MCP_pipeline_does_not_overwrite_DB_query");
            FailAt(L"MCP_SIDE_COMPLETE");
            mcpPipeline->Cancel();mcpPipeline.reset();
            Apply(mcpData,"STATUS STATE=WAIT_TOP_RESULT MODE=BENCH SESSION=MCP_FIXTURE PASSAGE=3 REQUEST=5",GetTickCount64());
            Apply(mcpData,"INSPECT SESSION=MCP_FIXTURE PASSAGE=3 REQUEST=5 VIEW=TOP PRODUCT=UNKNOWN",GetTickCount64());
            ULONGLONG clock=100;
            mcpPipeline=std::make_unique<CVisionIntegration>(mcpData,freshSerial,[&]{return clock;});
            mcpPipeline->Pump();FailAt(L"MCP_TIMEOUT_PENDING");
            clock+=25000;mcpData.work.receivedTick=GetTickCount64();mcpPipeline->Pump();mcpDialog.PumpInspection();
            Wait([&]{return freshMemory->Last()=="INSPECT_ERROR MCP_FIXTURE 3 5\n";},"bounded PC inspection timeout");
            Observe(mcpData.currentInspection.phase==L"ERROR"&&mcpData.currentInspection.inspection->executionStatus==L"FAULT","deadline_is_execution_error_not_quality_HOLD");
            const auto afterTimeout=freshMemory->Writes();for(int i=0;i<10;++i)mcpPipeline->Pump();
            Observe(freshMemory->Writes()==afterTimeout,"expired_inspection_no_automatic_retry");
            mcpPipeline->Cancel();freshSerial.Disconnect();mcpPipeline.reset();
            mcpDialog.DestroyWindow();m_pMainWnd=nullptr;SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
        }catch(const std::exception& e){++failures;log<<"HARNESS_ERROR "<<e.what()<<std::endl;}
        log<<"SUMMARY checks="<<total<<" compatibility_failures="<<failures<<"; memory Serial / saved image / MFC UI fixture only"<<std::endl;
        log.close();return FALSE;
    }
    int ExitInstance() override {CWinApp::ExitInstance();return failures?2:0;}
} mergeCheckApp;
