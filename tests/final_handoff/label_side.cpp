// Tests the real integrated controller with host-only Arduino/Servo stubs.
// The archived 47-group main is included only for its fixtures, never executed.
#define main archived_integration_main
#include "../integration/main_aux_sorting/test.cpp"
#undef main

void settings() {
  I::transferMs[0]=MainAuxSettings::TRANSFER_TOP_MS;
  I::transferMs[1]=MainAuxSettings::TRANSFER_SIDE_MS;
  I::mapping[0]=MainAuxSettings::LABEL_DESTINATION;
  I::mapping[1]=MainAuxSettings::PIN_DESTINATION;
  I::mapping[2]=MainAuxSettings::LENS_DESTINATION;
}
void fresh() { reset(); settings(); }
void reachSide() {
  CHECK(M::cycle.route==M::LABEL_ROUTE);
  state(M::SEEK_SIDE);
  hostInputs[24]=LOW; I::update(); tick(900);
  CHECK(M::state==M::SIDE_SETTLE && !M::motorOutput);
  tick(300); CHECK(M::state==M::WAIT_SIDE_RESULT);
  hostInputs[24]=HIGH; tick(110);
  CHECK(!A::belt.output && !A::guide.servo.attached());
}
void labelAtSide(bool external=false) {
  fresh();
  if(external) command("SESSION LABELSIDE");
  homes(); top();
  if(external) command("TOP_RESULT "+std::string(M::session)+" "+
      std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request)+" MCP3008 DEFECT");
  else command("TEST MCP_LABEL_MISSING");
  CHECK(M::cycle.top==M::DEFECT && M::cycle.defects==1);
  CHECK(M::cycle.left==M::NOT_RUN && M::cycle.right==M::NOT_RUN);
  reachSide();
}
std::string context() {
  return std::string(M::session)+" "+std::to_string(M::cycle.id)+" "+std::to_string(M::cycle.request);
}
void acceptedLabel(M::Verdict left, M::Verdict right, uint8_t bits) {
  CHECK(M::cycle.route==M::LABEL_ROUTE && M::cycle.top==M::DEFECT);
  CHECK(M::cycle.left==left && M::cycle.right==right && M::cycle.defects==bits);
  CHECK(M::state!=M::WAIT_ROUTE_CHOICE);
  waitFor([]{return M::state==M::TRANSFER_AUX && M::motorOutput;});
  CHECK(I::handoff.origin==I::SIDE_ORIGIN && I::handoff.duration==4500);
  CHECK(A::auxApi.route==A::AUX_LEFT);
}
int main() {
  int passed=0;
  const char *current="boot";
  auto run=[&](const char *name, const std::function<void()> &test) {
    current=name; test(); ++passed; std::cout<<"PASS "<<name<<"\n";
  };
  try {
    run("boot defaults with no automatic actuation",[]{
      // Exercise real initialized defaults before fixture reset replaces them.
      std::fill(std::begin(hostInputs),std::end(hostInputs),HIGH);
      hostInputs[26]=LOW; // Released NC contact connected, same physical baseline as current firmware.
      I::begin(); tick(110);
      CHECK(M::state==M::IDLE && M::labelPolicy==M::INSPECT_SIDE);
      CHECK(I::transferMs[0]==8000 && I::transferMs[1]==4500);
      CHECK(I::mapping[0]==0 && I::mapping[1]==2 && I::mapping[2]==1);
      CHECK(!MainAuxSettings::DEFAULT_LABEL_DIRECT);
      CHECK(!M::axes[0].servo.attached() && !M::axes[1].servo.attached());
      CHECK(!A::guide.servo.attached()); allOff();
    });
    run("DIRECT cannot disable required SIDE",[]{
      fresh(); command("LABEL_POLICY DIRECT");
      CHECK(M::labelPolicy==M::INSPECT_SIDE && M::state==M::IDLE); allOff();
      tick(50); CHECK(Serial.output.find("ERROR LABEL_SIDE_REQUIRED")!=std::string::npos);
      command("LABEL_POLICY SIDE"); CHECK(M::labelPolicy==M::INSPECT_SIDE);
    });
    run("TOP label fixes route before SIDE and retains not-run fields",[]{
      fresh(); homes(); top(); command("TEST MCP_LABEL_MISSING");
      CHECK(M::cycle.route==M::LABEL_ROUTE && M::cycle.defects==1);
      CHECK(M::cycle.left==M::NOT_RUN && M::cycle.right==M::NOT_RUN);
      CHECK(M::state!=M::WAIT_LABEL_POLICY && M::state!=M::WAIT_AUX_READY);
      CHECK(!A::guide.servo.attached() && A::beltIdle()); reachSide();
    });
    run("label only still inspects both sides then LABEL",[]{
      labelAtSide(); command("TEST SIDE_PASS"); acceptedLabel(M::PASS,M::PASS,1);
    });
    run("label plus LEFT pin keeps both causes",[]{
      labelAtSide(); command("TEST LEFT_PIN_MISSING"); acceptedLabel(M::DEFECT,M::PASS,3);
    });
    run("label plus RIGHT pin keeps both causes",[]{
      labelAtSide(); command("TEST RIGHT_PIN_MISSING"); acceptedLabel(M::PASS,M::DEFECT,3);
    });
    run("label plus both pin sides keeps raw sides and one pin bit",[]{
      labelAtSide(true); command("SIDE_RESULT "+context()+" DEFECT DEFECT");
      acceptedLabel(M::DEFECT,M::DEFECT,3); CHECK(!M::cycle.simulated);
    });
    run("label plus uncertain LEFT keeps HOLD without fake pin defect",[]{
      labelAtSide(true); command("SIDE_RESULT "+context()+" HOLD PASS");
      acceptedLabel(M::HOLD,M::PASS,1);
    });
    run("label plus pin and uncertain side still keeps LABEL destination",[]{
      labelAtSide(true); command("SIDE_RESULT "+context()+" HOLD DEFECT");
      acceptedLabel(M::HOLD,M::DEFECT,3);
    });
    run("label plus two uncertain sides preserves both statuses",[]{
      labelAtSide(); command("TEST SIDE_HOLD"); acceptedLabel(M::HOLD,M::HOLD,1);
    });
    run("normal MCP still uses S2",[]{
      fresh(); homes(); top(); side(); command("TEST SIDE_PASS");
      state(M::WAIT_CLEAR); CHECK(M::cycle.route==M::MCP_OK && M::ejectAxis==1);
      CHECK(M::homeReady(1)); allOff();
    });
    run("normal camera still uses S1",[]{
      fresh(); homes(); top(); command("TEST CAM_PASS"); state(M::WAIT_CLEAR);
      CHECK(M::cycle.route==M::CAMERA_OK && M::ejectAxis==0); allOff();
    });
    run("pin without label still uses PIN",[]{
      fresh(); homes(); top(); side(); command("TEST LEFT_PIN_MISSING");
      waitFor([]{return M::state==M::TRANSFER_AUX;});
      CHECK(M::cycle.route==M::PIN_ROUTE && M::cycle.defects==2);
      CHECK(A::auxApi.route==A::AUX_END);
    });
    run("SIDE HOLD without label still uses HOLD",[]{
      fresh(); homes(); top(); side(); command("TEST SIDE_HOLD");
      waitFor([]{return M::state==M::TRANSFER_AUX;});
      CHECK(M::cycle.route==M::HOLD_ROUTE && M::cycle.defects==0);
    });
    run("pin plus HOLD without label keeps existing unresolved-policy wait",[]{
      fresh(); command("SESSION PINHOLD"); homes(); top(); side();
      command("SIDE_RESULT "+context()+" DEFECT HOLD");
      CHECK(M::state==M::WAIT_ROUTE_CHOICE && M::cycle.defects==2); allOff();
    });
    run("lens route unchanged",[]{
      fresh(); homes(); top(); command("TEST CAM_LENS_MISSING");
      waitFor([]{return M::state==M::TRANSFER_AUX;});
      CHECK(M::cycle.route==M::LENS_ROUTE && A::auxApi.route==A::AUX_RIGHT);
    });
    run("STOP during label SIDE movement never restarts",[]{
      fresh(); homes(); top(); command("TEST MCP_LABEL_MISSING"); state(M::SEEK_SIDE);
      command("STOP"); tick(15000);
      CHECK(M::state==M::STOPPED && M::cycle.defects==1); allOff();
    });
    run("STOP invalidates late SIDE result",[]{
      labelAtSide(true); const auto old=context(); command("STOP");
      command("SIDE_RESULT "+old+" DEFECT DEFECT"); tick(12000);
      CHECK(M::state==M::STOPPED && M::cycle.defects==1);
      CHECK(M::cycle.left==M::NOT_RUN && M::cycle.right==M::NOT_RUN); allOff();
    });
    run("previous TOP request cannot become current SIDE result",[]{
      fresh(); command("SESSION STALECHECK"); homes(); top(); const auto old=context();
      command("TOP_RESULT "+old+" MCP3008 DEFECT"); reachSide();
      const auto request=M::cycle.request;
      command("SIDE_RESULT "+old+" DEFECT DEFECT");
      CHECK(M::state==M::WAIT_SIDE_RESULT && M::cycle.request==request && M::cycle.defects==1);
      CHECK(M::cycle.left==M::NOT_RUN); allOff();
    });
    run("SIDE execution error faults instead of label release",[]{
      labelAtSide(true); command("INSPECT_ERROR "+context());
      CHECK(M::state==M::FAULT && !strcmp(M::lastReason,"INSPECTION_EXECUTION_ERROR"));
      CHECK(M::cycle.defects==1 && M::cycle.left==M::NOT_RUN); allOff();
    });
    run("SIDE timeout faults instead of skipped or fake PASS",[]{
      labelAtSide(); M::resultTimeoutMs=100; tick();
      CHECK(M::state==M::FAULT && !strcmp(M::lastReason,"INSPECTION_TIMEOUT"));
      CHECK(M::cycle.left==M::NOT_RUN && M::cycle.right==M::NOT_RUN); allOff();
    });
    run("duplicate SIDE cannot overwrite accepted causes or route",[]{
      labelAtSide(true); const auto old=context(); command("SIDE_RESULT "+old+" DEFECT PASS");
      command("SIDE_RESULT "+old+" PASS PASS"); acceptedLabel(M::DEFECT,M::PASS,3);
    });
    run("LABEL from SIDE retains measured timing and explicit empty gate",[]{
      labelAtSide(); command("TEST RIGHT_PIN_MISSING"); acceptedLabel(M::PASS,M::DEFECT,3);
      CHECK(I::handoff.auxStartDelay==1000); const auto start=M::motorAt;
      state(M::WAIT_CLEAR); CHECK(M::elapsedMs(M::motorOffAt,start)==4500);
      waitFor([]{return I::handoff.phase==I::WAIT_EMPTY;});
      CHECK(M::cycle.route==M::LABEL_ROUTE && M::cycle.defects==3); allOff();
      command("CLEAR"); CHECK(M::state==M::WAIT_CLEAR);
      command("VERIFYEMPTY"); command("CLEAR"); CHECK(M::state==M::IDLE); allOff();
    });
    std::cout<<"PASS "<<passed<<" label SIDE policy groups; host mocks only, no COM/DB access\n";
    return 0;
  } catch(const std::exception &e) {
    std::cerr<<"FAIL "<<current<<": "<<e.what()<<" after "<<passed<<" groups state="<<M::stateName()<<" reason="<<M::lastReason<<"\n";
    return 1;
  }
}
