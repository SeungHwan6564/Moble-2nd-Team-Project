// One adapter, one mocked session/work, alternating saved frames. No hardware.
#define FINAL025_EMBED_CONTROL
#include "final02_control_check.cpp"
#include "Core/CVisionIntegration.h"
#include "Communication/CWorkOrderClient.h"
#include <fstream>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
namespace fs=std::filesystem;

static void AutoRecipes(integration::Request& r){
    r.model_version="YOLO26n-28aeacd-20261021";
    r.criteria_version="whole-product-4classes-conf060-qualified-v2";
    r.product_recipes={{"CAMERA_MODULE","CAM_TOP@qualified-v2",r.model_version,r.criteria_version},
        {"MCP3008","MCP_TOP_SIDE@qualified-v2",r.model_version,r.criteria_version}};
}
static void Gates(const fs::path& root){
    ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();
    Check(f.commands.CanSubmit(L"AUTO_START"),"mixed work with both recipes should enable START");
    BindMockWork(f.data,root,L"CAMERA_MODULE");
    Check(!f.commands.CanSubmit(L"AUTO_START"),"legacy camera work silently used for mixed START");
    Check(f.data.StartBlockedReason().Find(L"혼합")>=0,"legacy work start reason not explicit");
    BindMockWork(f.data,root,L"MIXED");
    f.data.DisconnectCamera(L"RIGHT");Check(!f.commands.CanSubmit(L"AUTO_START"),"mixed START ignored RIGHT camera");
    auto recipes=f.data.operations.Recipes();
    recipes.back().mcpRecipeToken=L"missing@version";CString reason;
    Check(f.data.operations.SetRecipes(recipes,L"explicit broken catalog fixture",reason),"fixture catalog install");
    Check(!f.data.AutomaticRecipesBlockedReason().IsEmpty(),"missing child recipe allowed AUTO");
}
static void StorageScope(const fs::path& root){
    integration::Reply unresolved;unresolved.top="DEFECT";unresolved.left="HOLD";unresolved.right="PASS";
    Check(unresolved.finalization_pending(),"label DEFECT/SIDE HOLD was assigned a final storage policy");
    Check(unresolved.top=="DEFECT"&&unresolved.left=="HOLD","raw quality evidence was rewritten");
    unresolved.left="DEFECT";Check(!unresolved.finalization_pending(),"label+pin defects incorrectly treated as uncertain aggregate");
    integration::Options o;o.model_config=root/"integration/pc/config/yolo.yml";
    o.top_file=root/"vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg";
    o.left_file=root/"build/mixed-fixtures/left.png";o.right_file=root/"build/mixed-fixtures/right.png";
    o.evidence_dir=root/"build/mixed-fixtures/scope-evidence";
    integration::Request top{1,"MIX_SCOPE","TOP",1,1};top.work_order_id=2;top.work_product="CAMERA_MODULE";
    top.recipe_token="CAM_TOP@qualified-v2";AutoRecipes(top);
    integration::Engine e(o);const auto t=e.inspect(top);
    Check(t.completed&&t.command.find("MCP3008 PASS")!=std::string::npos,"work scope vetoed correct recognition");
    Check(t.applied_recipe_token=="MCP_TOP_SIDE@qualified-v2"&&!t.upload,"wrong applied recipe or premature upload");
    auto side=top;side.view="SIDE_LEFT_RIGHT";side.request=2;const auto s=e.inspect(side);
    Check(s.completed&&s.left=="PASS"&&s.right=="PASS","saved actual LEFT/RIGHT originals no longer PASS");
    Check(!s.upload&&s.storage_note.find("STORAGE_BLOCKED:")==0,"MCP stored under camera work ID2");
    Check(!s.evidence_path.empty()&&fs::exists(fs::u8path(s.evidence_path)/"evidence.json"),"blocked result evidence lost");
    cv::FileStorage audit((fs::u8path(s.evidence_path)/"evidence.json").string(),cv::FileStorage::READ);
    Check(int(audit["storage_work_id"])==0&&int(audit["candidate_work_id"])==2,"blocked audit invented eligible work ID");
    top.passage=2;top.request=3;top.work_order_id=0;const auto noId=e.inspect(top);
    Check(noId.completed&&!noId.upload,"unverified ID fabricated or stopped recognition");
    auto changed=top;changed.view="SIDE_LEFT_RIGHT";changed.request=4;changed.work_order_id=9;
    Check(!e.inspect(changed).completed,"SIDE rebound to another work ID");
    top.passage=3;top.request=5;top.work_order_id=701;top.work_product="MIXED";
    top.product_recipes[1].criteria="different";
    const auto bad=e.inspect(top);Check(!bad.completed&&bad.command.find("INSPECT_ERROR ")==0,"recipe version mismatch became quality HOLD");
    top.passage=4;top.request=6;AutoRecipes(top);
    o.top_file=root/"build/mixed-fixtures/blank.png";cv::imwrite(o.top_file.string(),cv::Mat(480,640,CV_8UC3,cv::Scalar(0,0,0)));
    integration::Engine unknown(o);const auto u=unknown.inspect(top);
    Check(u.completed&&u.product=="UNKNOWN"&&u.top=="HOLD"&&!u.upload&&u.applied_recipe_token.empty(),"UNKNOWN was assigned a product/recipe/work");
    o.top_file=root/"build/mixed-fixtures/absent.png";integration::Engine broken(o);const auto failure=broken.inspect(top);
    Check(!failure.completed&&failure.command.find("INSPECT_ERROR ")==0&&!failure.upload,"capture failure mapped to HOLD");
}
static void FourPassages(const fs::path& root,const CString& api){
    const bool actual=!api.IsEmpty();if(actual)Check(api.Left(17)==L"http://127.0.0.1:","mixed storage must use isolated loopback API");
    auto ini=root/"build/mixed-fixtures/mfc.ini";
    {std::ofstream out(ini);out<<"[Integration]\nEnabled=1\nRoot="<<root.generic_string()<<"\nMode=files\nModelConfig=integration/pc/config/yolo.yml\n"
        <<"TopFile=build/mixed-fixtures/top.png\nLeftFile=build/mixed-fixtures/left.png\nRightFile=build/mixed-fixtures/right.png\n"
        <<"ApiEnabled="<<(actual?1:0)<<"\nApiMode=store\nOutbox=build/mixed-fixtures/mfc-outbox\n";}
    SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",ini.c_str());
    ControlFixture f;f.Bind();f.Live();f.WorkAndFrames();f.data.pcInspectionOwner=false;
    CVisionIntegration pipeline(f.data,f.serial);CWorkOrderClient client;
    if(actual){
        const auto gen=client.Connect(api);f.data.ConnectWorkOrders(api,gen);
        Wait([&]{WorkOrderEvent e;while(client.TryPop(e))f.data.ApplyWorkOrderEvent(e,GetTickCount64());return f.data.work.fresh;},"actual mixed work");
    }
    const auto wid=f.data.work.server.id;const auto token=f.data.work.server.recipeToken;
    Check(wid>0&&token==L"MIXED_AUTO@qualified-v2","not a real/explicit mock mixed work");
    auto pump=[&]{
        if(actual){WorkOrderEvent e;while(client.TryPop(e))f.data.ApplyWorkOrderEvent(e,GetTickCount64());}
        else f.data.work.receivedTick=GetTickCount64();
        f.Pump();pipeline.Pump();
    };
    std::ofstream wires(root/"build/mixed-fixtures/normal-wire.txt");
    std::ofstream receipts(root/"build/mixed-fixtures/receipts.txt");
    unsigned request=0;
    for(unsigned passage=1;passage<=4;++passage){
        const bool camera=passage%2==1;
        const auto photo=root/(camera?"vision/top_yolo/dataset/images/val/camera_normal_1792387433975769.jpg":"vision/top_yolo/dataset/images/val/mcp3008_normal_1792388239113560.jpg");
        fs::copy_file(photo,root/"build/mixed-fixtures/top.png",fs::copy_options::overwrite_existing);
        // Explicit fresh mock camera evidence, not a physical camera claim.
        for(const auto* role:{L"TOP",L"LEFT",L"RIGHT"}){
            CameraFrameSnapshot frame;frame.channel=role;frame.sequence=passage+10;frame.connected=true;frame.receivedTick=GetTickCount64();
            frame.encodedImage=std::make_shared<const std::vector<BYTE>>(std::vector<BYTE>{1});f.data.PublishCameraFrame(frame);
        }
        f.Report("IDLE","LIVE");f.Prepared();f.Feed("PONG SESSION="+f.session);
        f.Until([&]{return f.data.machine.lastPongTick+100>=GetTickCount64();},"fresh mock PONG");
        Check(f.commands.Submit(L"AUTO_START"),"same mixed work did not permit next START");f.Written();
        f.Feed("STATE=WAIT_PRODUCT SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=128");f.Done();
        const auto topRequest=++request;
        f.Feed("STATUS STATE=WAIT_TOP_RESULT MODE=LIVE SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request));
        f.Feed("INSPECT SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request)+" VIEW=TOP PRODUCT=UNKNOWN");
        const auto top="TOP_RESULT F02_CASE "+std::to_string(passage)+" "+std::to_string(request)+(camera?" CAMERA_MODULE PASS":" MCP3008 PASS");
        Wait([&]{pump();return f.Wrote(top);},"actual ONNX alternating TOP");wires<<top<<"\n";wires.flush();
        Check(f.data.currentInspection.workRecipeToken==token,"work token changed with recognized product");
        Check(f.data.currentInspection.localRecipeToken==(camera?L"CAM_TOP@qualified-v2":L"MCP_TOP_SIDE@qualified-v2"),"applied child recipe not chosen after TOP");
        if(!camera){
            ++request;
            f.Feed("STATUS STATE=WAIT_SIDE_RESULT MODE=LIVE SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request));
            f.Feed("INSPECT SESSION=F02_CASE PASSAGE="+std::to_string(passage)+" REQUEST="+std::to_string(request)+" VIEW=SIDE_LEFT_RIGHT PRODUCT=MCP3008");
            const auto side="SIDE_RESULT F02_CASE "+std::to_string(passage)+" "+std::to_string(request)+" PASS PASS";
            Wait([&]{pump();return f.Wrote(side);},"original OpenCV LEFT/RIGHT PASS");wires<<side<<"\n";wires.flush();
        }
        Check(f.data.currentInspection.inspection&&f.data.currentInspection.inspection->finalJudgment==L"PASS","current passage result not PASS");
        Check(f.data.currentInspection.serverWorkOrderId==wid&&f.data.work.server.id==wid,"product change rebound work ID");
        Check(!f.data.currentInspection.inspection->inspectionId.IsEmpty(),"inspection UUID missing");
        if(actual){
            Wait([&]{pump();return f.data.workStorage.size()>=passage;},"actual mixed API storage");
            const auto& r=f.data.workStorage.back();Check(r.workId==wid&&!r.dbPassageId.IsEmpty(),"mixed receipt lost real work/DB ID");
            receipts<<CStringA(r.dbPassageId).GetString()<<" "<<CStringA(r.inspectionId).GetString()<<" "<<(camera?"CAMERA_MODULE":"MCP3008")<<"\n";receipts.flush();
        }
        // MCU requires operator-confirmed empty/CLEAR, then a NEW START. No job/recipe changes.
        f.Report("WAIT_CLEAR","LIVE",true,true,0,true,false,"NONE",passage);f.Prepared();
        Check(f.commands.Submit(L"CLEAR"),"normal passage CLEAR request");f.Written();
        f.Feed("OPERATOR_EMPTY_ACK PREVIOUS_PASSAGE="+std::to_string(passage)+"; not an automatic exit sensor");
        f.Feed("STATE=IDLE SESSION=F02_CASE PASSAGE=0 MOTOR_PWM=0");f.Report("IDLE","LIVE");f.Done();pump();
        Check(f.data.work.server.id==wid&&f.data.work.server.recipeToken==token,"CLEAR changed work/recipe");
        std::cout<<"PASSAGE "<<passage<<" TOP_REQUEST "<<topRequest<<" "<<(camera?"CAMERA_MODULE/S1":"MCP3008/SIDE/S2")<<" work="<<wid<<"\n";
    }
    Check(f.Count("SESSION "+f.session)==1,"mixed flow reselected/rebound MCU session");
    client.Disconnect();SetEnvironmentVariableW(L"MOBLE_PIPELINE_CONFIG",nullptr);
}
int wmain(int argc,wchar_t** argv){
    try{Check(argc>=2,"root required");const fs::path root=argv[1];
        Gates(root);StorageScope(root);FourPassages(root,argc>=3?CString(argv[2]):CString());
        std::cout<<"PASS "<<checks<<" mixed automatic/MFC/storage-scope assertions; saved photos/MemoryChannel only; no hardware\n";return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL mixed after "<<checks<<": "<<e.what()<<"\n";return 1;}
}
