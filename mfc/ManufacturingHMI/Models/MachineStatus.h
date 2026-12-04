#pragma once
#include <afxstr.h>
#include "../Communication/CMegaBenchProtocol.h"

// MCU report snapshot. Output values do not prove physical motion or discharge.
struct MachineStatus
{
    // Stage-1 serial observations are independent of server inspection IDs.
    std::uint64_t serialGeneration = 0;
    ULONGLONG lastSerialTick = 0;
    ULONGLONG lastTopSensorTick = 0, lastSideSensorTick = 0;
    CString reportedMcuState, mcuSession, mcuView;
    std::uint32_t mcuPassage = 0, mcuRequest = 0, lastInspectionRequest = 0;
    MegaRequestContext requestContext;
    bool stopRequested = false, stopWritten = false;
    // Optional versioned MCU run report. These are observations, never PC sequencing.
    bool continuousSupported=false, continuousKnown=false, continuousEnabled=false, inputAllowed=false;
    ULONGLONG continuousTick=0;
    std::uint64_t continuousGeneration=0;
    std::uint32_t continuousPassage=0;
    CString continuousSession, continuousPhase;
    // Optional D26 NC input report; absence never means a healthy ESTOP.
    bool estopSupported=false, estopKnown=false, estopOpen=false, estopLatched=false;
    ULONGLONG estopTick=0;
    bool connected = false;
    bool fresh = false;
    // Each known flag is set only by an explicit sensor value in an MCU report.
    // False by default means unknown, never a received "not detected" value.
    bool topIrKnown = false;
    bool topIr = false;
    bool sideIrKnown = false;
    bool sideIr = false; // One shared position sensor for LEFT/RIGHT inspection.
    bool inspectionBusy = false;
    CString mode = L"UNKNOWN";
    CString state = L"UNKNOWN";
    CString processStep = L"UNKNOWN";
    CString mainConveyor = L"UNKNOWN";
    CString subConveyor = L"UNKNOWN";
    CString servoState = L"UNKNOWN";
    CString inspectionId;
    // MCU-reported route acknowledgement is distinct from the AI target route.
    // Empty values mean no matching route report, not successful discharge.
    CString acceptedRouteCode;
    CString routeInspectionId;
    CString lastReceived;
    CString faultMessage;
    int faultCode = 0;
    // FINAL-02: reported command preparation, never a second product FSM.
    CString requestedSession;
    bool sessionWritten=false, sessionEcho=false, externalSessionConfirmed=false;
    ULONGLONG lastPongTick=0, preparationTick=0, statusBeginTick=0, auxTick=0;
    unsigned preparationParts=0;
    bool preparationComplete=false;
    bool homeReady[2]={false,false}, axisMoving[2]={false,false};
    int homeAngle[2]={-1,-1};
    bool timingReady[3]={false,false,false};
    bool topClear=false, sideClear=false;
    bool mainPwmKnown=false, auxKnown=false, auxReady=false, auxStopLatch=false;
    unsigned mainPwm=0, auxPhase=0;
    int auxPwm=0, auxPending=0;
    CString linkPhase;
    bool operatorEmptyConfirmed=false, resumeConfirmed=false, clearEcho=false;
    // Optional v0.4 manual extension. Never inferred from old v0.3 reports.
    bool manualProtocol=false, manualActive=false;
    ULONGLONG manualTick=0;
    std::uint32_t manualToken=0;
    CString manualSession, manualKind, manualResult;
    int manualTarget[3]={-1,-1,-1};
};

struct CommandResult
{
    CString id;
    CString command;
    CString argument;
    CString phase = L"IDLE";
    CString ackText = L"대기 중인 명령 없음";
    CString statusText = L"후속 상태 없음";
    CString reason;
};
