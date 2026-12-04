#pragma once
#include <afxstr.h>
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "CMegaBenchProtocol.h"
struct SerialFrames {
    // Raw bounded lines; framing does not validate JSON or Mega text.
    std::vector<std::string> lines;
    size_t oversizedLines=0, droppedLines=0;
};
// Kept for compatibility with the original MFC line-framing seam.
class CJsonLinesFramer {
public:
    explicit CJsonLinesFramer(size_t maxLineBytes=8192);
    SerialFrames Append(const char*,size_t);
    void Reset();
    size_t BufferedBytes() const;
private:
    size_t m_limit;
    std::string m_buffer;
    bool m_discardUntilNewline=false;
};
// Constructing the manager never opens a device. Tests inject a memory channel.
class ISerialChannel {
public:
    virtual ~ISerialChannel()=default;
    virtual bool Open(const CString&,unsigned,CString& error)=0;
    virtual bool Read(char*,size_t,size_t& received,CString& error)=0;
    virtual bool Write(const std::string&,CString& error)=0;
    virtual void Close()=0;
};
struct SerialEvent {
    enum class Kind { Line, Written, Error } kind=Kind::Line;
    std::uint64_t generation=0,sequence=0;
    std::string text;
};
class CSerialManager {
public:
    explicit CSerialManager(std::unique_ptr<ISerialChannel> channel={});
    ~CSerialManager();
    CSerialManager(const CSerialManager&)=delete;
    CSerialManager& operator=(const CSerialManager&)=delete;
    bool Connect(const CString&,unsigned);
    void Disconnect();
    bool IsConnected() const;
    // v0.3 preparation/recovery plus bounded typed v0.4 manual commands; no arbitrary config.
    bool SendLine(const CString&);
    bool SendPriorityStop();
    void CancelEnvironmentSettings();
    bool AcknowledgeRecovered(std::uint64_t generation);
    // Typed inspection results remain separate from preparation/control commands.
    void ArmInspection(const MegaRequestContext&);
    bool SendInspectionResult(const MegaRequestContext&,const std::string&);
    std::vector<SerialEvent> DrainEvents();
    std::uint64_t Generation() const { return m_generation; }
    CString LastError() const;
    SerialFrames FrameReceivedBytes(const char*,size_t);
    size_t FramingErrorCount() const { return m_framingErrors; }
    size_t ParsingErrorCount() const { return 0; } // Protocol adapter owns parsing.
private:
    std::unique_ptr<ISerialChannel> m_channel;
    CJsonLinesFramer m_framer;
    std::thread m_worker;
    mutable std::mutex m_mutex;
    std::deque<std::string> m_queries;
    std::deque<SerialEvent> m_events;
    std::atomic<bool> m_connected{false},m_quit{false};
    std::atomic<std::uint64_t> m_generation{0};
    std::atomic<size_t> m_framingErrors{0};
    bool m_stopQueued=false;
    bool m_resultStopLatched=false;
    bool m_clearWritten=false,m_clearEcho=false,m_clearRecoveryReady=false;
    std::string m_sessionCandidate;
    bool m_sessionWritten=false,m_sessionEcho=false,m_sessionConfirmed=false;
    bool m_continuousEnabled=false,m_stateContextKnown=false;
    std::string m_stateSession;
    std::uint32_t m_statePassage=0;
    MegaRequestContext m_resultContext;
    std::string m_resultLine;
    CString m_lastError;
    void Run(std::uint64_t);
    void Push(SerialEvent);
    void Fail(const CString&,std::uint64_t);
};
