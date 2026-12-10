#include "flush_request.h"

#include "base_test_fixture.h"

#include <library/cpp/testing/unittest/registar.h>

using namespace NKikimr;
using namespace NThreading;

namespace NYdb::NBS::NBlockStore::NStorage::NPartitionDirect {

////////////////////////////////////////////////////////////////////////////////

Y_UNIT_TEST_SUITE(TFlushRequestTest)
{
    Y_UNIT_TEST_F(AllOK, TBaseFixture)
    {
        Init();

        THostRoute route{.SourceHostIndex = 0, .DestinationHostIndex = 0};
        TFlushHint hint;
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(42),
            .Range = TBlockRange16::WithLength(10, 3)});
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(43),
            .Range = TBlockRange16::WithLength(20, 3)});

        auto flushRequest = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0),
            LogTitle,
            VChunkConfig,
            DirectBlockGroup,
            route,
            std::move(hint),
            NWilson::TSpan());

        auto future = flushRequest->GetFuture();
        flushRequest->Run();

        UNIT_ASSERT_VALUES_EQUAL(false, future.HasValue());

        UNIT_ASSERT_VALUES_EQUAL(1, FlushPromises.size());
        SetFlushResult(
            TDBGFlushResponse{.Errors{MakeError(S_OK), MakeError(S_OK)}},
            false);

        UNIT_ASSERT_VALUES_EQUAL(true, future.HasValue());
        const auto& response = future.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(2, response.FlushOk.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(42).Print(),
            response.FlushOk[0].Print());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(43).Print(),
            response.FlushOk[1].Print());
        UNIT_ASSERT_VALUES_EQUAL(0, response.FlushFailed.size());
        UNIT_ASSERT_EQUAL_C(route, response.Route, response.Route.DebugPrint());
    }

    Y_UNIT_TEST_F(PartialOK, TBaseFixture)
    {
        Init();

        THostRoute route{.SourceHostIndex = 1, .DestinationHostIndex = 2};
        TFlushHint hint;
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(42),
            .Range = TBlockRange16::WithLength(10, 3)});
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(43),
            .Range = TBlockRange16::WithLength(20, 3)});

        auto flushRequest = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0),
            LogTitle,
            VChunkConfig,
            DirectBlockGroup,
            route,
            std::move(hint),
            NWilson::TSpan());

        auto future = flushRequest->GetFuture();
        flushRequest->Run();

        UNIT_ASSERT_VALUES_EQUAL(false, future.HasValue());

        UNIT_ASSERT_VALUES_EQUAL(1, FlushPromises.size());
        SetFlushResult(
            TDBGFlushResponse{.Errors{MakeError(S_OK), MakeError(E_FAIL)}},
            false);

        UNIT_ASSERT_VALUES_EQUAL(true, future.HasValue());
        const auto& response = future.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(1, response.FlushOk.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(42).Print(),
            response.FlushOk[0].Print());
        UNIT_ASSERT_VALUES_EQUAL(1, response.FlushFailed.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(43).Print(),
            response.FlushFailed[0].Print());
        UNIT_ASSERT_EQUAL_C(route, response.Route, response.Route.DebugPrint());
    }

    Y_UNIT_TEST_F(AllFailed, TBaseFixture)
    {
        Init();

        THostRoute route{.SourceHostIndex = 1, .DestinationHostIndex = 2};
        TFlushHint hint;
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(42),
            .Range = TBlockRange16::WithLength(10, 3)});
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(43),
            .Range = TBlockRange16::WithLength(20, 3)});

        auto flushRequest = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0),
            LogTitle,
            VChunkConfig,
            DirectBlockGroup,
            route,
            std::move(hint),
            NWilson::TSpan());

        auto future = flushRequest->GetFuture();
        flushRequest->Run();

        UNIT_ASSERT_VALUES_EQUAL(false, future.HasValue());

        UNIT_ASSERT_VALUES_EQUAL(1, FlushPromises.size());
        SetFlushResult(
            TDBGFlushResponse{.Errors{MakeError(E_FAIL), MakeError(E_FAIL)}},
            false);

        UNIT_ASSERT_VALUES_EQUAL(true, future.HasValue());
        const auto& response = future.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(0, response.FlushOk.size());
        UNIT_ASSERT_VALUES_EQUAL(2, response.FlushFailed.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(42).Print(),
            response.FlushFailed[0].Print());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(43).Print(),
            response.FlushFailed[1].Print());
        UNIT_ASSERT_EQUAL_C(route, response.Route, response.Route.DebugPrint());
    }

    Y_UNIT_TEST_F(FailOnTimeout, TBaseFixture)
    {
        Init();
        DirectBlockGroup->Oracle.FlushRequestTimeout = TDuration::Seconds(5);

        THostRoute route{.SourceHostIndex = 1, .DestinationHostIndex = 2};
        TFlushHint hint;
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(42),
            .Range = TBlockRange16::WithLength(10, 3)});
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(43),
            .Range = TBlockRange16::WithLength(20, 3)});

        auto flushRequest = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0),
            LogTitle,
            VChunkConfig,
            DirectBlockGroup,
            route,
            std::move(hint),
            NWilson::TSpan());

        auto future = flushRequest->GetFuture();
        flushRequest->Run();

        UNIT_ASSERT_VALUES_EQUAL(false, future.HasValue());

        UNIT_ASSERT_VALUES_EQUAL(1, FlushPromises.size());
        UNIT_ASSERT_VALUES_EQUAL(1, ScheduledTasks.size());
        UNIT_ASSERT_VALUES_EQUAL(
            DirectBlockGroup->Oracle.FlushRequestTimeout,
            ScheduledTasks[0].Delay);
        // Timeout.
        ScheduledTasks[0].Callback();

        UNIT_ASSERT_VALUES_EQUAL(true, future.HasValue());
        const auto& response = future.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(0, response.FlushOk.size());
        UNIT_ASSERT_VALUES_EQUAL(2, response.FlushFailed.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(42).Print(),
            response.FlushFailed[0].Print());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(43).Print(),
            response.FlushFailed[1].Print());
        UNIT_ASSERT_EQUAL_C(route, response.Route, response.Route.DebugPrint());
    }

    Y_UNIT_TEST_F(NewerFlushAfterRetryWithOldTransportPending, TBaseFixture)
    {
        Init();
        DirectBlockGroup->Oracle.FlushRequestTimeout = TDuration::Seconds(5);
        TBlocksDirtyMap map(
            CreateArenaAllocatorPool(), VChunkConfig, true, DirtyMapStateProto,
            BlockSize, VChunkBlockCount);
        const auto hosts = THostMask::MakeAll(3);
        auto add = [&](ui64 lsn, ui16 block) {
            auto range = TBlockRange16::WithLength(block, 1);
            map.RegisterInflightWrite(MakeKey(lsn), range);
            map.WriteFinished(MakeKey(lsn), range, hosts, hosts);
        };
        add(10, 1);
        add(20, 0);

        const THostRoute route{.SourceHostIndex = 0, .DestinationHostIndex = 0};
        auto initial = map.MakeFlushHint(1);
        for (const auto& [other, hint]: initial.GetAllHints()) {
            if (other != route) {
                map.FlushFinished(other, MakePBufferKeys(hint.Segments), {});
            }
        }
        auto hint = initial.GetAllHints().at(route);
        UNIT_ASSERT_VALUES_EQUAL(hint.Segments.size(), 2);
        UNIT_ASSERT_VALUES_EQUAL(hint.Segments[0].PBufferKey.Lsn, 10);
        UNIT_ASSERT_VALUES_EQUAL(hint.Segments[1].PBufferKey.Lsn, 20);
        auto executor = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0), LogTitle, VChunkConfig, DirectBlockGroup,
            route, std::move(hint), NWilson::TSpan());
        auto response = executor->GetFuture();
        executor->Run();
        UNIT_ASSERT_VALUES_EQUAL(ScheduledTasks.size(), 1);
        UNIT_ASSERT_VALUES_EQUAL(FlushPromises.size(), 1);
        ScheduledTasks.front().Callback();
        const auto& timedOut = response.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(timedOut.FlushFailed.size(), 2);
        map.FlushFinished(route, timedOut.FlushOk, timedOut.FlushFailed);

        add(30, 0);
        auto retry = map.MakeFlushHint(1);
        UNIT_ASSERT_VALUES_EQUAL(retry.GetAllHints().size(), 1);
        const auto& segments = retry.GetAllHints().at(route).Segments;
        UNIT_ASSERT_VALUES_EQUAL(segments.size(), 2);
        UNIT_ASSERT_VALUES_EQUAL(segments[0].PBufferKey.Lsn, 10);
        UNIT_ASSERT_VALUES_EQUAL(segments[1].PBufferKey.Lsn, 20);
        UNIT_ASSERT(map.MakeFlushHint(1).Empty());

        map.FlushFinished(route, MakePBufferKeys(segments), {});
        auto newer = map.MakeFlushHint(1);
        const auto& next = newer.GetAllHints().at(route).Segments;
        UNIT_ASSERT_VALUES_EQUAL(next.size(), 1);
        UNIT_ASSERT_VALUES_EQUAL(next.front().PBufferKey.Lsn, 30);
        UNIT_ASSERT(!FlushPromises.front().GetFuture().HasValue());
        map.FlushFinished(route, MakePBufferKeys(next), {});
        SetFlushResult(
            TDBGFlushResponse{.Errors{MakeError(S_OK), MakeError(S_OK)}}, false);
        UNIT_ASSERT_VALUES_EQUAL(response.GetValue().FlushFailed.size(), 2);
        UNIT_ASSERT(response.GetValue().FlushOk.empty());
        Cerr << "caller: timeout [10,20], retry confirmed, overlapping 30 admitted"
             << " with original transport pending, late OK ignored" << Endl;
    }

    Y_UNIT_TEST_F(CooldownDelaysFlushRequest, TBaseFixture)
    {
        Init();

        // When the oracle reports a non-zero cooldown, the flush request must
        // not be issued immediately. Instead it is scheduled after the
        // cooldown delay.
        const auto cooldown = TDuration::MilliSeconds(30);
        DirectBlockGroup->Oracle.FlushRequestCooldown = cooldown;
        DirectBlockGroup->Oracle.FlushRequestTimeout = TDuration::Seconds(5);

        THostRoute route{.SourceHostIndex = 1, .DestinationHostIndex = 2};
        TFlushHint hint;
        hint.Segments.push_back(TPBufferSegment{
            .PBufferKey = MakeKey(42),
            .Range = TBlockRange16::WithLength(10, 3)});

        auto flushRequest = std::make_shared<TFlushRequestExecutor>(
            Runtime->GetActorSystem(0),
            LogTitle,
            VChunkConfig,
            DirectBlockGroup,
            route,
            std::move(hint),
            NWilson::TSpan());

        auto future = flushRequest->GetFuture();
        flushRequest->Run();

        // No flush request is issued yet - only the cooldown was scheduled.
        UNIT_ASSERT_VALUES_EQUAL(false, future.HasValue());
        UNIT_ASSERT_VALUES_EQUAL(0, FlushPromises.size());
        UNIT_ASSERT_VALUES_EQUAL(1, ScheduledTasks.size());
        UNIT_ASSERT_VALUES_EQUAL(cooldown, ScheduledTasks[0].Delay);

        // Fire the cooldown timer - the actual flush request is now issued.
        ScheduledTasks[0].Callback();

        UNIT_ASSERT_VALUES_EQUAL(1, FlushPromises.size());
        // A request timeout is scheduled once the flush actually starts.
        UNIT_ASSERT_VALUES_EQUAL(2, ScheduledTasks.size());
        UNIT_ASSERT_VALUES_EQUAL(
            DirectBlockGroup->Oracle.FlushRequestTimeout,
            ScheduledTasks[1].Delay);

        SetFlushResult(TDBGFlushResponse{.Errors{MakeError(S_OK)}}, false);

        UNIT_ASSERT_VALUES_EQUAL(true, future.HasValue());
        const auto& response = future.GetValue();
        UNIT_ASSERT_VALUES_EQUAL(1, response.FlushOk.size());
        UNIT_ASSERT_VALUES_EQUAL(
            MakeKey(42).Print(),
            response.FlushOk[0].Print());
        UNIT_ASSERT_VALUES_EQUAL(0, response.FlushFailed.size());
        UNIT_ASSERT_EQUAL_C(route, response.Route, response.Route.DebugPrint());
    }
}

////////////////////////////////////////////////////////////////////////////////

}   // namespace NYdb::NBS::NBlockStore::NStorage::NPartitionDirect
