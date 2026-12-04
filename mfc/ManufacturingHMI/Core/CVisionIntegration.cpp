#include "pch.h"
#include "CVisionIntegration.h"
#include <filesystem>

namespace {
CString Wide(const std::string& text){
    const int n=MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),nullptr,0);
    CString value;auto p=value.GetBuffer(n);MultiByteToWideChar(CP_UTF8,0,text.data(),static_cast<int>(text.size()),p,n);value.ReleaseBuffer(n);return value;
}
std::wstring Ini(const std::filesystem::path& file,const wchar_t* key,const wchar_t* fallback=L""){
    wchar_t value[2048]{};GetPrivateProfileStringW(L"Integration",key,fallback,value,2048,file.c_str());return value;
}
integration::Request Request(const MegaRequestContext& c){return {c.connection,c.session,c.view,c.passage,c.request};}
bool SamePassage(const MegaRequestContext& a,const MegaRequestContext& b){
    return a.connection==b.connection&&a.session==b.session&&a.passage==b.passage;
}
bool SamePassage(const MegaRequestContext& a,const integration::Request& b){
    return a.connection==b.connection&&a.session==b.session&&a.passage==b.passage;
}
constexpr ULONGLONG ResultTimeoutMs=25000;
}
CVisionIntegration::CVisionIntegration(CDataManager& data,CSerialManager& serial,Clock clock,UploadSender uploader)
    :m_data(data),m_serial(serial),m_clock(std::move(clock)),
     m_uploader(uploader?std::move(uploader):integration::persist_upload){
    wchar_t file[2048]{};
    if(!GetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",file,2048))return;
    std::filesystem::path config=std::filesystem::absolute(file);
    if(Ini(config,L"Enabled",L"0")!=L"1")return;
    try{
        const auto root=std::filesystem::weakly_canonical(config.parent_path()/Ini(config,L"Root",L"../../.."));
        m_api=Ini(config,L"ApiEnabled",L"0")==L"1";
        m_validateOnly=Ini(config,L"ApiMode",L"validate")!=L"store";
        m_url=Ini(config,L"ApiUrl");
        m_outbox=root/Ini(config,L"Outbox",L"build/mfc-upload-outbox");
        m_data.uploadRetryAvailable=m_api;
        integration::Options options;options.model_config=root/Ini(config,L"ModelConfig",L"integration/pc/config/yolo.yml");
        // MFC never trusts the historical INI WorkOrderId; only an API receipt binds a cycle.
        options.work_order_id=0;
        const auto identity=integration::model_identity(options.model_config);
        m_data.visionModelVersion=Wide(identity.model);m_data.visionCriteriaVersion=Wide(identity.criteria);
        m_data.LoadLocalWorkRecipes((root/Ini(config,L"RecipeCatalog",L"integration/pc/config/work_recipes.ini")).c_str());
        options.live_cameras=Ini(config,L"Mode",L"files")==L"live";
        options.camera_mapping_confirmed=Ini(config,L"CamerasConfirmed",L"0")==L"1";
        options.top_device=_wtoi(Ini(config,L"TopDevice",L"-1").c_str());
        options.left_device=_wtoi(Ini(config,L"LeftDevice",L"-1").c_str());
        options.right_device=_wtoi(Ini(config,L"RightDevice",L"-1").c_str());
        const auto fixture=[&](const wchar_t* key){const auto s=Ini(config,key);return s.empty()?std::filesystem::path{}:root/s;};
        options.top_file=fixture(L"TopFile");options.left_file=fixture(L"LeftFile");options.right_file=fixture(L"RightFile");

        options.evidence_dir=m_outbox/"inspection-evidence";
        if(m_data.pcInspectionOwner)throw std::runtime_error("Another PC inspection adapter already owns this UI");
        m_worker=std::make_unique<integration::AsyncWorker>(options);
        m_data.pcInspectionOwner=true;
        m_data.currentInspection={};
        m_data.currentInspection.phase=L"WAITING_REQUEST";
        m_data.currentInspection.stateText=L"PC 검사 연결 준비 · MCU 검사 요청 대기";
        m_data.Log(L"[통합 비전] 요청별 TOP/SIDE 검사 연결 준비 · COM 자동 연결/장비 구동 없음");
    }catch(const std::exception& e){m_data.Log(L"[통합 비전 설정 오류] "+Wide(e.what()));}
}
CVisionIntegration::~CVisionIntegration(){
    m_data.uploadRetryAvailable=false;
    if(m_worker){Cancel();m_data.pcInspectionOwner=false;}
}
void CVisionIntegration::RetireCycleLease(){
    m_gate.cancel();m_activeContext={};m_deadlineTick=0;
    m_cycleWork={};m_cycleContext={};m_cycleRecipes.clear();m_appliedRecipe.Empty();
    m_serial.ArmInspection({});if(m_worker)m_worker->cancel();
}
void CVisionIntegration::Cancel(){
    RetireCycleLease();
    if(m_data.liveVision)m_data.liveVisionStale=true;
    if(m_data.pcInspectionOwner){
        m_data.currentInspection={};m_data.currentInspection.stale=true;
        m_data.currentInspection.phase=L"CANCELLED";
        m_data.currentInspection.stateText=L"검사 요청 취소 · 정지/연결/회차 확인 필요";
    }
}
void CVisionIntegration::StopForStorageBacklog(){
    // Preserve every accepted immutable upload; STOP cancels only equipment and
    // inspection leases. PumpUploads continues draining before the STOP check.
    m_data.liveStorageText=L"저장 전송 적체 · 원래 요청 보존 · 운전 정지 요청";
    m_data.storagePending=m_upload.valid()||!m_uploadQueue.empty();
    m_serial.SendPriorityStop();m_data.MarkSerialStopRequested();Cancel();m_cancelled=true;
    m_data.Log(L"[저장 적체 정지] 원래 검사/요청/작업/목적지를 보존 · 저장은 배경 처리 · 자동 재개 없음");
}
bool CVisionIntegration::QueueCompletedUpload(std::shared_ptr<const integration::Upload> upload,
    const std::wstring& url,std::uint64_t revision){
    // Only one inspection can finish at a time. Keep that already-completed
    // third waiting request, then inhibit further inspections instead of dropping it.
    m_uploadQueue.push_back({std::move(upload),url,revision});m_data.storagePending=true;
    if(m_uploadQueue.size()>2){StopForStorageBacklog();return false;}
    return true;
}
integration::Request CVisionIntegration::BoundRequest(const MegaRequestContext& c) const {
    auto r=Request(c);r.work_order_id=m_cycleWork.id;r.work_product=std::string(CStringA(m_cycleWork.product));
    r.recipe_token=std::string(CStringA(m_cycleWork.recipeToken));r.model_version=std::string(CStringA(m_cycleWork.modelVersion));
    r.criteria_version=std::string(CStringA(m_cycleWork.criteriaVersion));r.work_revision=m_cycleWork.revision;
    r.product_recipes=m_cycleRecipes;return r;
}
void CVisionIntegration::SetCurrent(const MegaRequestContext& context,
    std::shared_ptr<const ApiInspectionSnapshot> snapshot,const CString& phase,const CString& message){
    // One snapshot feeds the latest MFC UI; legacy fields are aliases for callers
    // of the original adapter, never an independently progressing result store.
    auto& current=m_data.currentInspection;
    current.hasContext=true;current.stale=false;current.context=context;
    current.serverWorkOrderId=m_cycleWork.id;current.workRecipeToken=m_cycleWork.recipeToken;
    current.candidateWorkOrderId=m_cycleWork.id;
    current.localRecipeToken=m_appliedRecipe;
    current.phase=phase;current.stateText=message;current.inspection=snapshot;
    m_data.liveVision=std::move(snapshot);m_data.liveVisionStale=false;
    m_data.liveVisionSequence=++m_sequence;
}
void CVisionIntegration::Pending(const MegaRequestContext& context){
    auto snapshot=std::make_shared<ApiInspectionSnapshot>();
    const auto& previous=m_data.currentInspection;
    if(context.view=="SIDE_LEFT_RIGHT"&&previous.hasContext&&previous.inspection&&SamePassage(previous.context,context))
        *snapshot=*previous.inspection;
    snapshot->dataSource=L"LOCAL_INSPECTION";
    if(snapshot->inspectionId.IsEmpty())snapshot->inspectionId=Wide(context.session+"_"+std::to_string(context.passage));
    snapshot->executionStatus=L"PENDING";snapshot->finalJudgment.Empty();
    if(context.view=="SIDE_LEFT_RIGHT")for(size_t i=1;i<3;++i){
        snapshot->cameras[i]=ApiCameraResult();snapshot->cameras[i].role=i==1?L"LEFT":L"RIGHT";
    }
    SetCurrent(context,snapshot,L"RUNNING",L"PC 현재 회차 검사 중 · 결과 대기");
    m_data.liveStorageText=L"검사 처리 중 · DB 저장 미시도";
}
void CVisionIntegration::Publish(const integration::Reply& result){
    if(!result.applied_recipe_token.empty())m_appliedRecipe=Wide(result.applied_recipe_token);
    auto snapshot=std::make_shared<ApiInspectionSnapshot>();
    const auto& previous=m_data.currentInspection;
    if(!result.completed&&result.context.view=="SIDE_LEFT_RIGHT"&&previous.hasContext&&previous.inspection&&
        SamePassage(previous.context,result.context))*snapshot=*previous.inspection;
    snapshot->dataSource=L"LOCAL_INSPECTION";
    if(!result.inspection_id.empty())snapshot->inspectionId=Wide(result.inspection_id);
    if(snapshot->inspectionId.IsEmpty())snapshot->inspectionId=Wide(result.context.session+"_"+std::to_string(result.context.passage));
    if(!result.product.empty())snapshot->componentType=Wide(result.product);
    snapshot->executionStatus=result.completed?L"PENDING":L"FAULT";snapshot->finalJudgment.Empty();
    if(result.completed&&result.product=="CAMERA_MODULE"){
        snapshot->executionStatus=L"COMPLETED";snapshot->finalJudgment=Wide(result.top);
    }else if(result.completed&&result.product=="UNKNOWN"&&result.top=="HOLD"){
        snapshot->executionStatus=L"COMPLETED";snapshot->finalJudgment=L"HOLD";
    }else if(result.completed&&!result.left.empty()&&!result.right.empty()){
        const bool hold=result.top=="HOLD"||result.left=="HOLD"||result.right=="HOLD";
        const bool defect=result.top=="DEFECT"||result.left=="DEFECT"||result.right=="DEFECT";
        if(!result.finalization_pending()){
            snapshot->executionStatus=L"COMPLETED";
            snapshot->finalJudgment=defect?L"DEFECT":hold?L"HOLD":L"PASS";
        } // 사용자 확정 DEFECT → HOLD → PASS. 채널별 HOLD와 MCU 분류 원문은 보존한다.
    }
    const std::string states[]={result.top,result.left,result.right};
    const std::vector<unsigned char>* images[]={&result.top_png,&result.left_png,&result.right_png};
    for(size_t i=0;i<3;++i){
        if(!result.completed&&result.context.view=="SIDE_LEFT_RIGHT"&&i==0)continue;
        auto& c=snapshot->cameras[i];c=ApiCameraResult();c.role=i==0?L"TOP":i==1?L"LEFT":L"RIGHT";
        c.status=states[i].empty()?L"PENDING":Wide(states[i]);
        if(result.completed&&(result.product=="CAMERA_MODULE"||result.product=="UNKNOWN")&&i)c.status=L"NOT_REQUIRED";
        if(!result.completed)c.status=L"ERROR";
        if(!images[i]->empty()){
            c.imageBytes=std::make_shared<const std::vector<BYTE>>(*images[i]);c.imageState=L"READY";
        }else c.imageState=c.status==L"NOT_REQUIRED"?L"NOT_REQUIRED":c.status==L"ERROR"?L"ERROR":L"NONE";
        if(c.status==L"ERROR")c.reason=Wide(result.error);
        else if(c.status==L"HOLD")c.reason=L"검사 근거 불충분 · 품질 보류";
    }
    snapshot->cameras[1].missingPins=result.left_pins;snapshot->cameras[2].missingPins=result.right_pins;
    if(result.top=="DEFECT")snapshot->cameras[0].defectCodes={result.product=="MCP3008"?L"MCP_LABEL_MISSING":L"CAM_LENS_MISSING"};
    for(size_t i=1;i<3;++i)if(snapshot->cameras[i].status==L"DEFECT")snapshot->cameras[i].defectCodes={L"MCP_PIN_MISSING"};
    const CString message=!result.completed?L"검사 실행 오류 · 정지/처리 결과는 MCU 보고 확인":
        snapshot->executionStatus==L"PENDING"?L"현재 요청 검사 완료 · 필수 검사/최종 처분 대기":
        L"현재 회차 검사 결과 수신 · 결과 송신 대기열 등록 / MCU 접수 별도";
    SetCurrent({result.context.connection,result.context.session,result.context.view,result.context.passage,result.context.request,true},
        snapshot,result.completed?L"COMPLETED":L"ERROR",message);
    m_data.liveStorageText=!result.completed?L"검사 실행 오류 · DB 저장 미시도":
        result.storage_note.empty()?L"전송 준비 · 저장 응답 전":Wide(result.storage_note);
    if(result.storage_note.find("Required MCP SIDE")==0)m_data.liveStorageText=L"MCP 측면 검사 대기 · DB 저장 미시도";
    if(result.product=="UNKNOWN"&&result.upload)m_data.liveStorageText=L"보류 검사 · 이미지 저장 응답 대기";
    if(result.storage_note.find("work_order_id")==0)m_data.liveStorageText=L"작업 번호 미설정 · DB 저장 미시도";
    if(result.upload&&!m_api)m_data.liveStorageText=L"API 전송 비활성 · DB 저장 미시도";
    if(result.storage_note.find("STORAGE_BLOCKED:")==0){
        m_data.currentInspection.serverWorkOrderId=0;
        m_data.liveStorageText=L"미저장 · 작업 품종/ID에 귀속하지 않음 · "+Wide(result.storage_note);
    }
    if(!result.evidence_path.empty())m_data.liveStorageText+=L" · 로컬 검사 근거 보존";
    if(!result.evidence_error.empty())m_data.liveStorageText+=L" · 로컬 근거 저장 실패: "+Wide(result.evidence_error);
}
void CVisionIntegration::PublishCameraFrames(CDataManager& data,const std::vector<integration::CameraPreview>& frames){
    const wchar_t* roles[]={L"TOP",L"LEFT",L"RIGHT"};
    for(const auto& input:frames){
        if(input.role<0||input.role>2)continue;
        const CString role=roles[input.role];
        if(!input.connected||!input.sequence||!input.received_tick_ms||input.received_tick_ms>GetTickCount64()||
            input.image.empty()||input.image.size()>24u*1024u*1024u){
            data.DisconnectCamera(role);
            if(!input.error.empty())data.Log(L"[실카메라 수신] "+role+L" · "+Wide(input.error));
            continue;
        }
        CameraFrameSnapshot frame;frame.channel=role;frame.sequence=input.sequence;
        frame.receivedTick=input.received_tick_ms;frame.connected=true;frame.demo=false;
        frame.processingState=L"LIVE";
        frame.encodedImage=std::make_shared<const std::vector<BYTE>>(input.image.begin(),input.image.end());
        data.PublishCameraFrame(frame); // Capture timestamp is never refreshed here.
    }
}
void CVisionIntegration::Pump(){
    PumpUploads();
    if(!m_worker)return;
    // Camera readiness must arrive before START, even with no MCU connection.
    PublishCameraFrames(m_data,m_worker->drain_frames());
    const auto now=m_clock?m_clock():GetTickCount64();const auto& machine=m_data.machine;
    const bool invalid=!machine.connected||!machine.fresh||machine.stopRequested||machine.reportedMcuState==L"FAULT"||machine.state==L"FAULT"||machine.faultCode!=0;
    if(invalid||m_lastConnection!=machine.serialGeneration){
        if(!m_cancelled||m_lastConnection!=machine.serialGeneration)Cancel();
        m_cancelled=true;m_lastConnection=machine.serialGeneration;
        if(invalid)return;
    }
    m_cancelled=false;
    const auto context=machine.requestContext;
    if(m_cycleWork.id>0&&(m_cycleWork.revision!=m_data.work.revision||!m_data.WorkBlockedReason().IsEmpty())){
        Cancel();m_serial.SendPriorityStop();m_data.MarkSerialStopRequested();m_data.Log(L"[검사 작업 무효] 이전 회차 취소 · 새 작업으로 재귀속하지 않음");return;
    }
    if(m_data.currentInspection.hasContext&&
        (m_data.currentInspection.context.session!=std::string(CStringA(machine.mcuSession))||
         m_data.currentInspection.context.passage!=machine.mcuPassage)){
        const auto& current=m_data.currentInspection;
        // STATE may arrive one UI pump before its matching RUN_STATUS. Keep only
        // the completed display during that bounded transition; this is never
        // input permission or a substitute for ContinuousRunFresh().
        const bool awaitingRunBoundary=!machine.continuousKnown&&machine.continuousSupported&&machine.continuousEnabled&&
            machine.continuousTick&&now>=machine.continuousTick&&now-machine.continuousTick<=3000&&
            machine.continuousGeneration==machine.serialGeneration&&machine.continuousSession==machine.mcuSession&&
            machine.continuousPassage==current.context.passage&&machine.mode==L"LIVE"&&machine.externalSessionConfirmed;
        const bool completedWait=!context.valid&&!m_gate.pending()&&!current.stale&&current.inspection&&
            current.inspection->executionStatus==L"COMPLETED"&&
            current.context.connection==machine.serialGeneration&&
            current.context.session==std::string(CStringA(machine.mcuSession))&&machine.mcuPassage==0&&
            machine.reportedMcuState==L"WAIT_PRODUCT"&&
            ((m_data.ContinuousRunFresh(now)&&machine.continuousEnabled&&machine.inputAllowed&&machine.continuousPhase==L"WAIT_PRODUCT")||awaitingRunBoundary);
        if(completedWait){
            // The latest completed pictures/judgment remain visible between
            // products. A real next TOP captures a new work/recipe lease.
            if(m_cycleContext.valid)RetireCycleLease();
        }else Cancel();
    }
    if(m_gate.pending()&&(!context.valid||!(Request(m_activeContext)==Request(context))))Cancel();
    if(m_gate.pending()&&m_deadlineTick&&now>=m_deadlineTick){
        m_gate.cancel();m_worker->cancel();m_deadlineTick=0;
        integration::Reply expired;expired.context=Request(context);expired.error="PC inspection response timeout";
        expired.command="INSPECT_ERROR "+context.session+" "+std::to_string(context.passage)+" "+std::to_string(context.request);
        if(m_serial.SendInspectionResult(context,expired.command))Publish(expired);
        m_data.Log(L"[통합 비전 기한 초과] 늦은 결과 폐기 · 자동 재검사 없음");
    }
    for(auto& result:m_worker->drain()){
        if(!context.valid||!(BoundRequest(context)==result.context)||!m_gate.accept(result.context,now)){
            m_data.Log(L"[통합 비전 폐기] 정지/만료/회차 변경 후 결과");continue;
        }
        if(!m_serial.SendInspectionResult(context,result.command)){
            m_data.Log(L"[통합 비전 송신 거부] STOP/회차/연결 확인 필요");continue;
        }
        Publish(result);m_data.Log(L"[통합 비전 결과 대기열] "+Wide(result.command)+L" · MCU 접수/물리 완료는 별도");
        if(result.upload&&m_api&&result.upload->work_order_id==m_cycleWork.id&&m_cycleWork.id>0){
            std::wstring url=m_cycleWork.baseUrl.GetString();
            url+=m_validateOnly?L"/api/v1/inspection-submissions/validate":L"/api/v1/inspection-submissions";
            if(!QueueCompletedUpload(result.upload,url,m_cycleWork.revision))return;
        }
    }
    if(context.valid&&context.view=="TOP"&&!SamePassage(m_cycleContext,context)){
        if(m_uploadQueue.size()>=2){StopForStorageBacklog();return;}
        const auto binding=m_data.CaptureInspectionWork();
        if(binding.id<=0||!m_data.AutomaticRecipesBlockedReason().IsEmpty()){
            m_serial.SendPriorityStop();m_data.MarkSerialStopRequested();m_data.Log(L"[검사 차단] 실제 유효 작업/제품별 검사 기준 없음");return;
        }
        m_cycleWork=binding;m_cycleContext=context;m_appliedRecipe.Empty();m_cycleRecipes.clear();
        for(const auto& recipe:m_data.AutomaticProductRecipes())m_cycleRecipes.push_back({
            std::string(CStringA(recipe.productType)),std::string(CStringA(recipe.id+L"@"+recipe.version)),
            std::string(CStringA(recipe.modelVersion)),std::string(CStringA(recipe.criteriaVersion))});
    }
    if(context.valid&&m_cycleWork.id>0&&m_gate.begin(BoundRequest(context),now,ResultTimeoutMs)){
        m_activeContext=context;m_deadlineTick=now+ResultTimeoutMs;
        m_serial.ArmInspection(context);
        if(!m_worker->submit(BoundRequest(context))){
            m_gate.cancel();m_deadlineTick=0;
            integration::Reply busy;busy.context=Request(context);busy.error="Previous camera operation still active";
            busy.command="INSPECT_ERROR "+context.session+" "+std::to_string(context.passage)+" "+std::to_string(context.request);
            if(m_serial.SendInspectionResult(context,busy.command))Publish(busy);
            m_data.Log(L"[통합 비전] 이전 촬영 작업 미종료 · 현재 회차 실행 오류 보고 · 자동 재실행 없음");
        }
        else{
            m_data.Log(L"[통합 비전 요청] "+Wide(context.view));
            Pending(context);
        }
    }
}
void CVisionIntegration::PumpUploads(){
    if(m_upload.valid()&&m_upload.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
        const auto receipt=m_upload.get();
        const CString text=receipt.saved?L"DB 저장 응답 · 회차 "+Wide(receipt.passage_id):
            receipt.validated?CString(L"검증 전용 완료 · DB 미저장"):L"전송 미완료 · outbox 보존: "+Wide(receipt.reason);
        if(m_data.liveVision&&m_data.liveVision->inspectionId==Wide(m_uploadInspectionId))m_data.liveStorageText=text;
        if(m_activeUpload){
            if(m_data.workStorage.size()>=100)m_data.workStorage.pop_front();
            m_data.workStorage.push_back({m_activeUpload->work_order_id,Wide(m_activeUpload->inspection_id),Wide(m_activeUpload->request_id),Wide(receipt.passage_id),text});
            m_activeUpload.reset();
        }
        m_data.Log(L"[통합 저장] "+Wide(m_uploadInspectionId)+L" · "+text);
    }
    if(!m_upload.valid()&&!m_recovery.valid()&&!m_uploadQueue.empty()){
        const auto task=m_uploadQueue.front();const auto upload=task.upload;
        const auto path=m_outbox;const auto url=task.url;const bool validate=m_validateOnly;
        const auto uploader=m_uploader;
        // Leave the queue intact if worker creation itself fails.
        try{m_upload=std::async(std::launch::async,[upload,path,url,validate,uploader]{return uploader(*upload,path,url,validate);});}
        catch(const std::exception& e){m_data.Log(L"[저장 작업 시작 실패] 원래 요청 보존 · "+Wide(e.what()));StopForStorageBacklog();return;}
        m_uploadQueue.pop_front();
        m_activeUpload=upload;
        m_uploadInspectionId=upload->inspection_id;
    }
    if(m_recovery.valid()&&m_recovery.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
        try{
            const auto restored=m_recovery.get();
            if(restored.scanned){
                m_data.uploadOutboxPending=restored.pending;m_data.uploadOutboxReview=restored.review+restored.blocked;
                m_data.uploadOutboxStatus.Format(L"미전송 %zu · 확인 필요 %zu · 완료 %zu",restored.pending,restored.review+restored.blocked,restored.completed);
                if(restored.validated)m_data.uploadOutboxStatus+=L" · 검증 자료 별도";
            }
            if(!restored.error.empty()){m_data.Log(L"[미전송 복원] "+Wide(restored.error));if(!restored.scanned)m_data.uploadOutboxStatus=L"보관함 확인 실패 · 재확인 대기";}
            for(const auto& item:restored.results){
                const auto& receipt=item.receipt;
                const CString text=receipt.saved?L"DB 저장 완료 · 회차 "+Wide(receipt.passage_id):receipt.validated?CString(L"검증 완료 · DB 미저장"):
                    receipt.retryable?CString(L"미전송 · 재시도 대기"):CString(L"확인 필요 · ")+Wide(receipt.reason);
                if(m_data.liveVision&&m_data.liveVision->inspectionId==Wide(item.inspection_id))m_data.liveStorageText=text;
                bool updated=false;
                for(auto& row:m_data.workStorage)if(row.inspectionId==Wide(item.inspection_id)&&row.requestId==Wide(item.request_id)){
                    row.dbPassageId=Wide(receipt.passage_id);row.outcome=text;updated=true;break;
                }
                if(!updated){if(m_data.workStorage.size()>=100)m_data.workStorage.pop_front();m_data.workStorage.push_back({item.work_order_id,Wide(item.inspection_id),Wide(item.request_id),Wide(receipt.passage_id),text});}
                m_data.Log(L"[미전송 재시도] "+Wide(item.inspection_id)+L" · "+text);
            }
        }catch(const std::exception& e){m_data.uploadOutboxStatus=L"보관함 확인 실패";m_data.Log(Wide(e.what()));}
    }
    const auto retryNow=GetTickCount64();
    if(m_api&&!m_outbox.empty()&&!m_upload.valid()&&!m_recovery.valid()&&m_uploadQueue.empty()&&
        (m_data.uploadRetryRequested||!m_lastRecoveryTick||retryNow-m_lastRecoveryTick>=5000)){
        const bool force=m_data.uploadRetryRequested;m_data.uploadRetryRequested=false;m_lastRecoveryTick=retryNow;
        CString base=m_data.serverBaseUrl;base.Trim();base.TrimRight(L"/");
        const std::wstring url=base.IsEmpty()?m_url:std::wstring(base.GetString())+(m_validateOnly?L"/api/v1/inspection-submissions/validate":L"/api/v1/inspection-submissions");
        const auto path=m_outbox;const bool validate=m_validateOnly;
        try{m_recovery=std::async(std::launch::async,[path,url,validate,force]{return integration::retry_pending_uploads(path,url,validate,force);});}
        catch(const std::exception& e){m_data.uploadOutboxStatus=L"재시도 작업 시작 실패";m_data.Log(Wide(e.what()));}
    }
    m_data.uploadRecoveryBusy=m_recovery.valid();
    m_data.storagePending=m_upload.valid()||!m_uploadQueue.empty();
}
