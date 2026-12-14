#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "tier0/icommandline.h"
#include "matchmaking/imatchframework.h"

struct Trace
{
    char calls[24];
    unsigned int length;
    bool valid;

    void Append(char listener, char event)
    {
        if (length + 2 >= sizeof(calls)) { valid = false; return; }
        calls[length++] = listener;
        calls[length++] = event;
        calls[length] = '\0';
    }
};

class Sink : public IMatchEventsSink
{
public:
    Sink(char id, Trace &trace, IMatchEventsSubscription &subscriptions)
        : m_id(id), m_trace(trace), m_subscriptions(subscriptions) {}

    void OnEvent(KeyValues *event)
    {
        const char *name = event->GetName();
        const int phase = event->GetInt("phase");
        if (phase < 1 || phase > 3 || strcmp(name, "FixtureEvent")) { m_trace.valid = false; return; }
        m_trace.Append(m_id, '0' + phase);

        if (m_id == 'A' && phase == 1)
        {
            KeyValues *data = new KeyValues("FixtureData");
            data->SetInt("answer", 42);
            m_subscriptions.RegisterEventData(data);
            m_subscriptions.Unsubscribe(this);
            KeyValues *next = new KeyValues("FixtureEvent");
            next->SetInt("phase", 2);
            m_subscriptions.BroadcastEvent(next);
        }
        else if (m_id == 'B' && phase < 3)
        {
            KeyValues *data = m_subscriptions.GetEventData("fixturedata");
            if (!data || data->GetInt("answer") != 42) m_trace.valid = false;
        }
    }

private:
    char m_id;
    Trace &m_trace;
    IMatchEventsSubscription &m_subscriptions;
};

int main(int argc, char **argv)
{
    if (argc != 2) return 1;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    setvbuf(stdout, NULL, _IONBF, 0);
    CommandLine()->CreateCmdLine(argc, argv);
    HMODULE dll = LoadLibraryA(argv[1]);
    if (!dll) { printf("LoadLibrary error %lu\n", GetLastError()); return 2; }
    CreateInterfaceFn create = reinterpret_cast<CreateInterfaceFn>(GetProcAddress(dll, "CreateInterface"));
    if (!create) return 3;
    int status = IFACE_FAILED;
    if (create("FixtureUnsupported000", &status) || status != IFACE_FAILED) return 4;
    IMatchFramework *framework = static_cast<IMatchFramework *>(create(IMATCHFRAMEWORK_VERSION_STRING, &status));
    if (!framework || status != IFACE_OK) return 5;
    IMatchTitle *title = framework->GetMatchTitle();
    IMatchEventsSubscription *subscriptions = framework->GetEventsSubscription();
    if (!title || !subscriptions || !framework->GetMatchNetworkMsgController() ||
        framework->GetMatchSession() || title->GetTotalNumPlayersSupported() != 2) return 6;
    printf("Match title players=%d flags=%llu\n", title->GetTotalNumPlayersSupported(), title->GetTitleSettingsFlags());
    Trace trace = {{0}, 0, true};
    Sink a('A', trace, *subscriptions);
    Sink b('B', trace, *subscriptions);
    subscriptions->Subscribe(&a);
    subscriptions->Subscribe(&b);
    subscriptions->Subscribe(&b);
    KeyValues *event = new KeyValues("FixtureEvent");
    event->SetInt("phase", 1);
    subscriptions->BroadcastEvent(event);
    subscriptions->Unsubscribe(&b);
    event = new KeyValues("FixtureEvent");
    event->SetInt("phase", 3);
    subscriptions->BroadcastEvent(event);
    subscriptions->Unsubscribe(&b);
    if (!trace.valid || strcmp(trace.calls, "A1B1B2B3")) return 7;
    printf("Match event delivery=%s\n", trace.calls);
    if (!FreeLibrary(dll)) return 8;
    return 0;
}
