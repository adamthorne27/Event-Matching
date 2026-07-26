# Linux Verification

- Date (UTC): `2026-07-11T08:42:16Z`
- Image tag: `matching-engine-ubuntu:24.04`
- Base image: `ubuntu:24.04`
- Workspace source mount: read-only
- Writable mounts: `build/linux`, `reports/linux`

## Compiler

```text
Ubuntu clang version 18.1.3 (1ubuntu1)
Target: aarch64-unknown-linux-gnu
Thread model: posix
InstalledDir: /usr/bin
```

## Results

### Debug CTest

```text
Internal ctest changing into directory: /workspace/build/linux/debug
Test project /workspace/build/linux/debug
      Start  1: EventTest.IsFixedSizeAndTriviallyCopyable
 1/93 Test  #1: EventTest.IsFixedSizeAndTriviallyCopyable ...............................................   Passed    0.00 sec
      Start  2: EventTest.FactoriesSetCanonicalFields
 2/93 Test  #2: EventTest.FactoriesSetCanonicalFields ...................................................   Passed    0.00 sec
      Start  3: EventTest.FnvIntegerEncodingUsesLowToHighBytes
 3/93 Test  #3: EventTest.FnvIntegerEncodingUsesLowToHighBytes ..........................................   Passed    0.00 sec
      Start  4: EventTest.CanonicalHashIgnoresObjectPadding
 4/93 Test  #4: EventTest.CanonicalHashIgnoresObjectPadding .............................................   Passed    0.00 sec
      Start  5: EventTest.CanonicalHashUsesSemanticFieldsInDeclarationOrder
 5/93 Test  #5: EventTest.CanonicalHashUsesSemanticFieldsInDeclarationOrder .............................   Passed    0.00 sec
      Start  6: FixedIdIndexTest.DeletionPreservesCollidingProbeChain
 6/93 Test  #6: FixedIdIndexTest.DeletionPreservesCollidingProbeChain ...................................   Passed    0.00 sec
      Start  7: FixedIdIndexTest.RejectsDuplicateAndFullTable
 7/93 Test  #7: FixedIdIndexTest.RejectsDuplicateAndFullTable ...........................................   Passed    0.00 sec
      Start  8: FixedIdIndexTest.ReportsSizeAndCapacityAcrossMutations
 8/93 Test  #8: FixedIdIndexTest.ReportsSizeAndCapacityAcrossMutations ..................................   Passed    0.00 sec
      Start  9: FixedIdIndexTest.RepeatedChurnAcceptsFreshIdsWithoutGrowingStorage
 9/93 Test  #9: FixedIdIndexTest.RepeatedChurnAcceptsFreshIdsWithoutGrowingStorage ......................   Passed    0.02 sec
      Start 10: MatchingTest.BetterPriceExecutesBeforeWorsePrice
10/93 Test #10: MatchingTest.BetterPriceExecutesBeforeWorsePrice ........................................   Passed    0.00 sec
      Start 11: MatchingTest.EqualPriceExecutesFifoAtMakerPrice
11/93 Test #11: MatchingTest.EqualPriceExecutesFifoAtMakerPrice .........................................   Passed    0.00 sec
      Start 12: MatchingTest.UnfilledRemainderRestsAtItsLimitPrice
12/93 Test #12: MatchingTest.UnfilledRemainderRestsAtItsLimitPrice ......................................   Passed    0.00 sec
      Start 13: MatchingTest.SellTakerUsesBestBidThenFifoAtMakerPrices
13/93 Test #13: MatchingTest.SellTakerUsesBestBidThenFifoAtMakerPrices ..................................   Passed    0.00 sec
      Start 14: OrderBookRejectionTest.FullCapacityRejectsMarketableAddWithoutMutation
14/93 Test #14: OrderBookRejectionTest.FullCapacityRejectsMarketableAddWithoutMutation ..................   Passed    0.00 sec
      Start 15: OrderBookRejectionTest.DuplicateIdLeavesDigestUnchanged
15/93 Test #15: OrderBookRejectionTest.DuplicateIdLeavesDigestUnchanged .................................   Passed    0.00 sec
      Start 16: OrderBookRejectionTest.InvalidSideLeavesDigestUnchanged
16/93 Test #16: OrderBookRejectionTest.InvalidSideLeavesDigestUnchanged .................................   Passed    0.00 sec
      Start 17: OrderBookRejectionTest.InvalidPriceLeavesDigestUnchanged
17/93 Test #17: OrderBookRejectionTest.InvalidPriceLeavesDigestUnchanged ................................   Passed    0.00 sec
      Start 18: OrderBookRejectionTest.ZeroQuantityLeavesDigestUnchanged
18/93 Test #18: OrderBookRejectionTest.ZeroQuantityLeavesDigestUnchanged ................................   Passed    0.00 sec
      Start 19: TradeBufferTest.MarksOverflowAndCanBeReset
19/93 Test #19: TradeBufferTest.MarksOverflowAndCanBeReset ..............................................   Passed    0.00 sec
      Start 20: OrderBookLifecycleTest.ReduceRetainsPriorityButIncreaseLosesIt
20/93 Test #20: OrderBookLifecycleTest.ReduceRetainsPriorityButIncreaseLosesIt ..........................   Passed    0.00 sec
      Start 21: OrderBookLifecycleTest.PriceChangeActsAsAggressiveReplacementWithOriginalSide
21/93 Test #21: OrderBookLifecycleTest.PriceChangeActsAsAggressiveReplacementWithOriginalSide ...........   Passed    0.00 sec
      Start 22: OrderBookLifecycleTest.AggressiveModifyFullyConsumedRemovesRetainedOrderId
22/93 Test #22: OrderBookLifecycleTest.AggressiveModifyFullyConsumedRemovesRetainedOrderId ..............   Passed    0.00 sec
      Start 23: OrderBookLifecycleTest.SamePriceIncreaseRequeuesWhenBookHasNoFreeSlots
23/93 Test #23: OrderBookLifecycleTest.SamePriceIncreaseRequeuesWhenBookHasNoFreeSlots ..................   Passed    0.00 sec
      Start 24: OrderBookLifecycleTest.CancelRemovesOrderAndReleasesCapacity
24/93 Test #24: OrderBookLifecycleTest.CancelRemovesOrderAndReleasesCapacity ............................   Passed    0.00 sec
      Start 25: OrderBookLifecycleTest.ExecutePartiallyReducesAndFullyRemovesOrder
25/93 Test #25: OrderBookLifecycleTest.ExecutePartiallyReducesAndFullyRemovesOrder ......................   Passed    0.00 sec
      Start 26: OrderBookLifecycleTest.UnchangedModifyIsAcceptedNoOp
26/93 Test #26: OrderBookLifecycleTest.UnchangedModifyIsAcceptedNoOp ....................................   Passed    0.00 sec
      Start 27: OrderBookLifecycleTest.InvalidOperationsDoNotMutateBook
27/93 Test #27: OrderBookLifecycleTest.InvalidOperationsDoNotMutateBook .................................   Passed    0.00 sec
      Start 28: OrderBookInvariantTest.EmptyBookHasCoherentStatsAndInvariants
28/93 Test #28: OrderBookInvariantTest.EmptyBookHasCoherentStatsAndInvariants ...........................   Passed    0.00 sec
      Start 29: OrderBookInvariantTest.FixedFiveHundredEventLifecycleStaysValid
29/93 Test #29: OrderBookInvariantTest.FixedFiveHundredEventLifecycleStaysValid .........................   Passed    0.01 sec
      Start 30: ParserTest.ParsesEveryValidShape
30/93 Test #30: ParserTest.ParsesEveryValidShape ........................................................   Passed    0.00 sec
      Start 31: ParserTest.ReportsAppliedForSyntacticallyValidInput
31/93 Test #31: ParserTest.ReportsAppliedForSyntacticallyValidInput .....................................   Passed    0.00 sec
      Start 32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens
32/93 Test #32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens .............................   Passed    0.00 sec
      Start 33: ParserTest.RejectsOutOfRangeIntegers
33/93 Test #33: ParserTest.RejectsOutOfRangeIntegers ....................................................   Passed    0.00 sec
      Start 34: ParserTest.HashesOriginalMalformedBytesAndLineNumber
34/93 Test #34: ParserTest.HashesOriginalMalformedBytesAndLineNumber ....................................   Passed    0.00 sec
      Start 35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers
35/93 Test #35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers ...........................   Passed    0.00 sec
      Start 36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap
36/93 Test #36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap ........................   Passed    0.00 sec
      Start 37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating
37/93 Test #37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating ............................   Passed    0.00 sec
      Start 38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating
38/93 Test #38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating .................................   Passed    0.00 sec
      Start 39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence
39/93 Test #39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence ................................   Passed    0.00 sec
      Start 40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions
40/93 Test #40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions ..............................   Passed    0.00 sec
      Start 41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed
41/93 Test #41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed .........................................   Passed    0.00 sec
      Start 42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport
42/93 Test #42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport ............................   Passed    0.00 sec
      Start 43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically
43/93 Test #43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically .......................   Passed    0.16 sec
      Start 44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections
44/93 Test #44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections .................   Passed    0.16 sec
      Start 45: WorkloadTest.SameSeedProducesIdenticalEventsAndExpectedCounts
45/93 Test #45: WorkloadTest.SameSeedProducesIdenticalEventsAndExpectedCounts ...........................   Passed    0.01 sec
      Start 46: WorkloadTest.DifferentSeedsChangeGeneratedEvents
46/93 Test #46: WorkloadTest.DifferentSeedsChangeGeneratedEvents ........................................   Passed    0.00 sec
      Start 47: WorkloadTest.RejectsActionRatiosThatDoNotTotalOneHundred
47/93 Test #47: WorkloadTest.RejectsActionRatiosThatDoNotTotalOneHundred ................................   Passed    0.00 sec
      Start 48: WorkloadTest.RejectsAggressiveAddRatioAboveOneHundred
48/93 Test #48: WorkloadTest.RejectsAggressiveAddRatioAboveOneHundred ...................................   Passed    0.00 sec
      Start 49: WorkloadTest.RejectsZeroMessagesAndZeroBookCapacity
49/93 Test #49: WorkloadTest.RejectsZeroMessagesAndZeroBookCapacity .....................................   Passed    0.00 sec
      Start 50: WorkloadTest.HeadlineStreamIsValidAndExercisesEveryMessageClass
50/93 Test #50: WorkloadTest.HeadlineStreamIsValidAndExercisesEveryMessageClass .........................   Passed    0.44 sec
      Start 51: WorkloadTest.AddHeavyLongStreamStaysWithinSmallBookCapacity
51/93 Test #51: WorkloadTest.AddHeavyLongStreamStaysWithinSmallBookCapacity .............................   Passed    0.44 sec
      Start 52: WorkloadTest.PersistedSeededArtifactReplaysThroughCli
52/93 Test #52: WorkloadTest.PersistedSeededArtifactReplaysThroughCli ...................................   Passed    0.21 sec
      Start 53: QueueUnitTest.AllVariantsHaveSameBoundedWraparoundContract
53/93 Test #53: QueueUnitTest.AllVariantsHaveSameBoundedWraparoundContract ..............................   Passed    0.00 sec
      Start 54: QueueUnitTest.AllVariantsRejectInvalidCapacities
54/93 Test #54: QueueUnitTest.AllVariantsRejectInvalidCapacities ........................................   Passed    0.00 sec
      Start 55: QueueUnitTest.ReportsRuntimeLockFreeMetadata
55/93 Test #55: QueueUnitTest.ReportsRuntimeLockFreeMetadata ............................................   Passed    0.00 sec
      Start 56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain
56/93 Test #56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain ................   Passed    0.00 sec
      Start 57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo
57/93 Test #57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo ...............................   Passed    0.01 sec
      Start 58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo
58/93 Test #58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo .......................   Passed    0.01 sec
      Start 59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder
59/93 Test #59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder ...........   Passed    0.02 sec
      Start 60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder
60/93 Test #60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder ...   Passed    0.03 sec
      Start 61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder
61/93 Test #61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder ............   Passed    0.07 sec
      Start 62: AllocationTest.WarmedReplayAndQueuePathPerformsZeroHeapAllocations
62/93 Test #62: AllocationTest.WarmedReplayAndQueuePathPerformsZeroHeapAllocations ......................   Passed    0.03 sec
      Start 63: BenchmarkSupportTest.UsesDocumentedDefaults
63/93 Test #63: BenchmarkSupportTest.UsesDocumentedDefaults .............................................   Passed    0.00 sec
      Start 64: BenchmarkSupportTest.ParsesOnlyExactKnownOptions
64/93 Test #64: BenchmarkSupportTest.ParsesOnlyExactKnownOptions ........................................   Passed    0.00 sec
      Start 65: BenchmarkSupportTest.RejectsInvalidOptionsWithStableErrors
65/93 Test #65: BenchmarkSupportTest.RejectsInvalidOptionsWithStableErrors ..............................   Passed    0.00 sec
      Start 66: BenchmarkSupportTest.UsesNearestRankPercentiles
66/93 Test #66: BenchmarkSupportTest.UsesNearestRankPercentiles .........................................   Passed    0.00 sec
      Start 67: BenchmarkSupportTest.CompressesAndQueriesExactLatencyHistogram
67/93 Test #67: BenchmarkSupportTest.CompressesAndQueriesExactLatencyHistogram ..........................   Passed    0.00 sec
      Start 68: BenchmarkSupportTest.HistogramPercentileRejectsMalformedEvidence
68/93 Test #68: BenchmarkSupportTest.HistogramPercentileRejectsMalformedEvidence ........................   Passed    0.00 sec
      Start 69: BenchmarkSupportTest.HistogramPercentileRejectsExhaustedRank
69/93 Test #69: BenchmarkSupportTest.HistogramPercentileRejectsExhaustedRank ............................   Passed    0.00 sec
      Start 70: BenchmarkSupportTest.WritersRejectMalformedHistogramsWithoutReplacingDestination
70/93 Test #70: BenchmarkSupportTest.WritersRejectMalformedHistogramsWithoutReplacingDestination ........   Passed    0.01 sec
      Start 71: BenchmarkSupportTest.WritersRejectEveryAggregateCounterOverflow
71/93 Test #71: BenchmarkSupportTest.WritersRejectEveryAggregateCounterOverflow .........................   Passed    0.02 sec
      Start 72: BenchmarkSupportTest.WritersRejectAggregateLatencySampleCountOverflow
72/93 Test #72: BenchmarkSupportTest.WritersRejectAggregateLatencySampleCountOverflow ...................   Passed    0.00 sec
      Start 73: BenchmarkSupportTest.WritersRejectPositiveWorkWithZeroElapsedTime
73/93 Test #73: BenchmarkSupportTest.WritersRejectPositiveWorkWithZeroElapsedTime .......................   Passed    0.00 sec
      Start 74: BenchmarkSupportTest.WritersRejectInconsistentZeroWorkZeroTime
74/93 Test #74: BenchmarkSupportTest.WritersRejectInconsistentZeroWorkZeroTime ..........................   Passed    0.00 sec
      Start 75: BenchmarkSupportTest.WritersAllowConsistentZeroWorkZeroTime
75/93 Test #75: BenchmarkSupportTest.WritersAllowConsistentZeroWorkZeroTime .............................   Passed    0.00 sec
      Start 76: BenchmarkSupportTest.UsesExactIntegerThroughputTargetAtUint64Boundary
76/93 Test #76: BenchmarkSupportTest.UsesExactIntegerThroughputTargetAtUint64Boundary ...................   Passed    0.00 sec
      Start 77: BenchmarkSupportTest.SummarizesTheValidatedAggregateUsedByReports
77/93 Test #77: BenchmarkSupportTest.SummarizesTheValidatedAggregateUsedByReports .......................   Passed    0.00 sec
      Start 78: BenchmarkSupportTest.SummaryRejectsMalformedRawEvidence
78/93 Test #78: BenchmarkSupportTest.SummaryRejectsMalformedRawEvidence .................................   Passed    0.00 sec
      Start 79: BenchmarkSupportTest.SharedReportsAllowZeroEngineClassCounters
79/93 Test #79: BenchmarkSupportTest.SharedReportsAllowZeroEngineClassCounters ..........................   Passed    0.00 sec
      Start 80: BenchmarkSupportTest.RejectsReportStatusesThatDisagreeWithPerRunEvidence
80/93 Test #80: BenchmarkSupportTest.RejectsReportStatusesThatDisagreeWithPerRunEvidence ................   Passed    0.01 sec
      Start 81: BenchmarkSupportTest.DerivesReconciliationFromEveryRawRunEquation
81/93 Test #81: BenchmarkSupportTest.DerivesReconciliationFromEveryRawRunEquation .......................   Passed    0.00 sec
      Start 82: BenchmarkSupportTest.DerivesInvariantFailureFromEveryRun
82/93 Test #82: BenchmarkSupportTest.DerivesInvariantFailureFromEveryRun ................................   Passed    0.00 sec
      Start 83: BenchmarkSupportTest.CapturesNamedBuildEnvironment
83/93 Test #83: BenchmarkSupportTest.CapturesNamedBuildEnvironment ......................................   Passed    0.00 sec
      Start 84: BenchmarkSupportTest.WritesEscapedReconciledJsonAndEquivalentMarkdownFromRawRuns
84/93 Test #84: BenchmarkSupportTest.WritesEscapedReconciledJsonAndEquivalentMarkdownFromRawRuns ........   Passed    0.00 sec
      Start 85: BenchmarkSupportTest.WritesPerRunCorrectnessEvidence
85/93 Test #85: BenchmarkSupportTest.WritesPerRunCorrectnessEvidence ....................................   Passed    0.00 sec
      Start 86: BenchmarkSupportTest.RecomputesStrictTargetFailuresFromChangedRawRuns
86/93 Test #86: BenchmarkSupportTest.RecomputesStrictTargetFailuresFromChangedRawRuns ...................   Passed    0.00 sec
      Start 87: EngineBenchmarkSmokeTest.ProcessesContinuousWarmupAndMeasuredStream
87/93 Test #87: EngineBenchmarkSmokeTest.ProcessesContinuousWarmupAndMeasuredStream .....................   Passed    0.04 sec
      Start 88: EngineBenchmarkSmokeTest.RequiresMatchTradesInAdditionToAllInputClasses
88/93 Test #88: EngineBenchmarkSmokeTest.RequiresMatchTradesInAdditionToAllInputClasses .................   Passed    0.01 sec
      Start 89: QueueBenchmarkSmokeTest.ReconcilesSixComparableQueueVariants
89/93 Test #89: QueueBenchmarkSmokeTest.ReconcilesSixComparableQueueVariants ............................   Passed    0.21 sec
      Start 90: QueueBenchmarkRunnerTest.RunsSixComparableVariants
90/93 Test #90: QueueBenchmarkRunnerTest.RunsSixComparableVariants ......................................   Passed    0.08 sec
      Start 91: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract
91/93 Test #91: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract .......................   Passed    0.00 sec
      Start 92: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities
92/93 Test #92: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities .................................   Passed    0.00 sec
      Start 93: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata
93/93 Test #93: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata .....................................   Passed    0.00 sec

100% tests passed, 0 tests failed out of 93

Label Time Summary:
allocation         =   0.03 sec*proc (1 test)
benchmark_smoke    =   0.33 sec*proc (4 tests)
concurrency        =   0.14 sec*proc (9 tests)
invariant          =   0.01 sec*proc (2 tests)
replay             =   0.35 sec*proc (15 tests)
unit               =   1.27 sec*proc (62 tests)

Total Test time (real) =   2.23 sec
```

### ASan/UBSan Supported CTest

```text
Internal ctest changing into directory: /workspace/build/linux/asan
Test project /workspace/build/linux/asan
      Start  1: EventTest.IsFixedSizeAndTriviallyCopyable
 1/88 Test  #1: EventTest.IsFixedSizeAndTriviallyCopyable ...............................................   Passed    0.01 sec
      Start  2: EventTest.FactoriesSetCanonicalFields
 2/88 Test  #2: EventTest.FactoriesSetCanonicalFields ...................................................   Passed    0.01 sec
      Start  3: EventTest.FnvIntegerEncodingUsesLowToHighBytes
 3/88 Test  #3: EventTest.FnvIntegerEncodingUsesLowToHighBytes ..........................................   Passed    0.01 sec
      Start  4: EventTest.CanonicalHashIgnoresObjectPadding
 4/88 Test  #4: EventTest.CanonicalHashIgnoresObjectPadding .............................................   Passed    0.01 sec
      Start  5: EventTest.CanonicalHashUsesSemanticFieldsInDeclarationOrder
 5/88 Test  #5: EventTest.CanonicalHashUsesSemanticFieldsInDeclarationOrder .............................   Passed    0.01 sec
      Start  6: FixedIdIndexTest.DeletionPreservesCollidingProbeChain
 6/88 Test  #6: FixedIdIndexTest.DeletionPreservesCollidingProbeChain ...................................   Passed    0.01 sec
      Start  7: FixedIdIndexTest.RejectsDuplicateAndFullTable
 7/88 Test  #7: FixedIdIndexTest.RejectsDuplicateAndFullTable ...........................................   Passed    0.01 sec
      Start  8: FixedIdIndexTest.ReportsSizeAndCapacityAcrossMutations
 8/88 Test  #8: FixedIdIndexTest.ReportsSizeAndCapacityAcrossMutations ..................................   Passed    0.01 sec
      Start  9: FixedIdIndexTest.RepeatedChurnAcceptsFreshIdsWithoutGrowingStorage
 9/88 Test  #9: FixedIdIndexTest.RepeatedChurnAcceptsFreshIdsWithoutGrowingStorage ......................   Passed    0.05 sec
      Start 10: MatchingTest.BetterPriceExecutesBeforeWorsePrice
10/88 Test #10: MatchingTest.BetterPriceExecutesBeforeWorsePrice ........................................   Passed    0.01 sec
      Start 11: MatchingTest.EqualPriceExecutesFifoAtMakerPrice
11/88 Test #11: MatchingTest.EqualPriceExecutesFifoAtMakerPrice .........................................   Passed    0.01 sec
      Start 12: MatchingTest.UnfilledRemainderRestsAtItsLimitPrice
12/88 Test #12: MatchingTest.UnfilledRemainderRestsAtItsLimitPrice ......................................   Passed    0.01 sec
      Start 13: MatchingTest.SellTakerUsesBestBidThenFifoAtMakerPrices
13/88 Test #13: MatchingTest.SellTakerUsesBestBidThenFifoAtMakerPrices ..................................   Passed    0.01 sec
      Start 14: OrderBookRejectionTest.FullCapacityRejectsMarketableAddWithoutMutation
14/88 Test #14: OrderBookRejectionTest.FullCapacityRejectsMarketableAddWithoutMutation ..................   Passed    0.01 sec
      Start 15: OrderBookRejectionTest.DuplicateIdLeavesDigestUnchanged
15/88 Test #15: OrderBookRejectionTest.DuplicateIdLeavesDigestUnchanged .................................   Passed    0.01 sec
      Start 16: OrderBookRejectionTest.InvalidSideLeavesDigestUnchanged
16/88 Test #16: OrderBookRejectionTest.InvalidSideLeavesDigestUnchanged .................................   Passed    0.01 sec
      Start 17: OrderBookRejectionTest.InvalidPriceLeavesDigestUnchanged
17/88 Test #17: OrderBookRejectionTest.InvalidPriceLeavesDigestUnchanged ................................   Passed    0.01 sec
      Start 18: OrderBookRejectionTest.ZeroQuantityLeavesDigestUnchanged
18/88 Test #18: OrderBookRejectionTest.ZeroQuantityLeavesDigestUnchanged ................................   Passed    0.01 sec
      Start 19: TradeBufferTest.MarksOverflowAndCanBeReset
19/88 Test #19: TradeBufferTest.MarksOverflowAndCanBeReset ..............................................   Passed    0.01 sec
      Start 20: OrderBookLifecycleTest.ReduceRetainsPriorityButIncreaseLosesIt
20/88 Test #20: OrderBookLifecycleTest.ReduceRetainsPriorityButIncreaseLosesIt ..........................   Passed    0.01 sec
      Start 21: OrderBookLifecycleTest.PriceChangeActsAsAggressiveReplacementWithOriginalSide
21/88 Test #21: OrderBookLifecycleTest.PriceChangeActsAsAggressiveReplacementWithOriginalSide ...........   Passed    0.01 sec
      Start 22: OrderBookLifecycleTest.AggressiveModifyFullyConsumedRemovesRetainedOrderId
22/88 Test #22: OrderBookLifecycleTest.AggressiveModifyFullyConsumedRemovesRetainedOrderId ..............   Passed    0.01 sec
      Start 23: OrderBookLifecycleTest.SamePriceIncreaseRequeuesWhenBookHasNoFreeSlots
23/88 Test #23: OrderBookLifecycleTest.SamePriceIncreaseRequeuesWhenBookHasNoFreeSlots ..................   Passed    0.01 sec
      Start 24: OrderBookLifecycleTest.CancelRemovesOrderAndReleasesCapacity
24/88 Test #24: OrderBookLifecycleTest.CancelRemovesOrderAndReleasesCapacity ............................   Passed    0.01 sec
      Start 25: OrderBookLifecycleTest.ExecutePartiallyReducesAndFullyRemovesOrder
25/88 Test #25: OrderBookLifecycleTest.ExecutePartiallyReducesAndFullyRemovesOrder ......................   Passed    0.01 sec
      Start 26: OrderBookLifecycleTest.UnchangedModifyIsAcceptedNoOp
26/88 Test #26: OrderBookLifecycleTest.UnchangedModifyIsAcceptedNoOp ....................................   Passed    0.01 sec
      Start 27: OrderBookLifecycleTest.InvalidOperationsDoNotMutateBook
27/88 Test #27: OrderBookLifecycleTest.InvalidOperationsDoNotMutateBook .................................   Passed    0.01 sec
      Start 28: OrderBookInvariantTest.EmptyBookHasCoherentStatsAndInvariants
28/88 Test #28: OrderBookInvariantTest.EmptyBookHasCoherentStatsAndInvariants ...........................   Passed    0.01 sec
      Start 29: OrderBookInvariantTest.FixedFiveHundredEventLifecycleStaysValid
29/88 Test #29: OrderBookInvariantTest.FixedFiveHundredEventLifecycleStaysValid .........................   Passed    0.04 sec
      Start 30: ParserTest.ParsesEveryValidShape
30/88 Test #30: ParserTest.ParsesEveryValidShape ........................................................   Passed    0.01 sec
      Start 31: ParserTest.ReportsAppliedForSyntacticallyValidInput
31/88 Test #31: ParserTest.ReportsAppliedForSyntacticallyValidInput .....................................   Passed    0.01 sec
      Start 32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens
32/88 Test #32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens .............................   Passed    0.01 sec
      Start 33: ParserTest.RejectsOutOfRangeIntegers
33/88 Test #33: ParserTest.RejectsOutOfRangeIntegers ....................................................   Passed    0.01 sec
      Start 34: ParserTest.HashesOriginalMalformedBytesAndLineNumber
34/88 Test #34: ParserTest.HashesOriginalMalformedBytesAndLineNumber ....................................   Passed    0.01 sec
      Start 35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers
35/88 Test #35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers ...........................   Passed    0.01 sec
      Start 36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap
36/88 Test #36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap ........................   Passed    0.01 sec
      Start 37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating
37/88 Test #37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating ............................   Passed    0.01 sec
      Start 38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating
38/88 Test #38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating .................................   Passed    0.01 sec
      Start 39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence
39/88 Test #39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence ................................   Passed    0.01 sec
      Start 40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions
40/88 Test #40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions ..............................   Passed    0.01 sec
      Start 41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed
41/88 Test #41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed .........................................   Passed    0.01 sec
      Start 42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport
42/88 Test #42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport ............................   Passed    0.01 sec
      Start 43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically
43/88 Test #43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically .......................   Passed    0.50 sec
      Start 44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections
44/88 Test #44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections .................   Passed    0.50 sec
      Start 45: WorkloadTest.SameSeedProducesIdenticalEventsAndExpectedCounts
45/88 Test #45: WorkloadTest.SameSeedProducesIdenticalEventsAndExpectedCounts ...........................   Passed    0.05 sec
      Start 46: WorkloadTest.DifferentSeedsChangeGeneratedEvents
46/88 Test #46: WorkloadTest.DifferentSeedsChangeGeneratedEvents ........................................   Passed    0.02 sec
      Start 47: WorkloadTest.RejectsActionRatiosThatDoNotTotalOneHundred
47/88 Test #47: WorkloadTest.RejectsActionRatiosThatDoNotTotalOneHundred ................................   Passed    0.01 sec
      Start 48: WorkloadTest.RejectsAggressiveAddRatioAboveOneHundred
48/88 Test #48: WorkloadTest.RejectsAggressiveAddRatioAboveOneHundred ...................................   Passed    0.01 sec
      Start 49: WorkloadTest.RejectsZeroMessagesAndZeroBookCapacity
49/88 Test #49: WorkloadTest.RejectsZeroMessagesAndZeroBookCapacity .....................................   Passed    0.01 sec
      Start 50: WorkloadTest.HeadlineStreamIsValidAndExercisesEveryMessageClass
50/88 Test #50: WorkloadTest.HeadlineStreamIsValidAndExercisesEveryMessageClass .........................   Passed    1.45 sec
      Start 51: WorkloadTest.AddHeavyLongStreamStaysWithinSmallBookCapacity
51/88 Test #51: WorkloadTest.AddHeavyLongStreamStaysWithinSmallBookCapacity .............................   Passed    1.50 sec
      Start 52: WorkloadTest.PersistedSeededArtifactReplaysThroughCli
52/88 Test #52: WorkloadTest.PersistedSeededArtifactReplaysThroughCli ...................................   Passed    0.68 sec
      Start 53: QueueUnitTest.AllVariantsHaveSameBoundedWraparoundContract
53/88 Test #53: QueueUnitTest.AllVariantsHaveSameBoundedWraparoundContract ..............................   Passed    0.01 sec
      Start 54: QueueUnitTest.AllVariantsRejectInvalidCapacities
54/88 Test #54: QueueUnitTest.AllVariantsRejectInvalidCapacities ........................................   Passed    0.01 sec
      Start 55: QueueUnitTest.ReportsRuntimeLockFreeMetadata
55/88 Test #55: QueueUnitTest.ReportsRuntimeLockFreeMetadata ............................................   Passed    0.01 sec
      Start 56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain
56/88 Test #56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain ................   Passed    0.01 sec
      Start 57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo
57/88 Test #57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo ...............................   Passed    0.02 sec
      Start 58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo
58/88 Test #58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo .......................   Passed    0.02 sec
      Start 59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder
59/88 Test #59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder ...........   Passed    0.04 sec
      Start 60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder
60/88 Test #60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder ...   Passed    0.04 sec
      Start 61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder
61/88 Test #61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder ............   Passed    0.13 sec
      Start 62: BenchmarkSupportTest.UsesDocumentedDefaults
62/88 Test #62: BenchmarkSupportTest.UsesDocumentedDefaults .............................................   Passed    0.01 sec
      Start 63: BenchmarkSupportTest.ParsesOnlyExactKnownOptions
63/88 Test #63: BenchmarkSupportTest.ParsesOnlyExactKnownOptions ........................................   Passed    0.01 sec
      Start 64: BenchmarkSupportTest.RejectsInvalidOptionsWithStableErrors
64/88 Test #64: BenchmarkSupportTest.RejectsInvalidOptionsWithStableErrors ..............................   Passed    0.01 sec
      Start 65: BenchmarkSupportTest.UsesNearestRankPercentiles
65/88 Test #65: BenchmarkSupportTest.UsesNearestRankPercentiles .........................................   Passed    0.01 sec
      Start 66: BenchmarkSupportTest.CompressesAndQueriesExactLatencyHistogram
66/88 Test #66: BenchmarkSupportTest.CompressesAndQueriesExactLatencyHistogram ..........................   Passed    0.01 sec
      Start 67: BenchmarkSupportTest.HistogramPercentileRejectsMalformedEvidence
67/88 Test #67: BenchmarkSupportTest.HistogramPercentileRejectsMalformedEvidence ........................   Passed    0.01 sec
      Start 68: BenchmarkSupportTest.HistogramPercentileRejectsExhaustedRank
68/88 Test #68: BenchmarkSupportTest.HistogramPercentileRejectsExhaustedRank ............................   Passed    0.01 sec
      Start 69: BenchmarkSupportTest.WritersRejectMalformedHistogramsWithoutReplacingDestination
69/88 Test #69: BenchmarkSupportTest.WritersRejectMalformedHistogramsWithoutReplacingDestination ........   Passed    0.03 sec
      Start 70: BenchmarkSupportTest.WritersRejectEveryAggregateCounterOverflow
70/88 Test #70: BenchmarkSupportTest.WritersRejectEveryAggregateCounterOverflow .........................   Passed    0.03 sec
      Start 71: BenchmarkSupportTest.WritersRejectAggregateLatencySampleCountOverflow
71/88 Test #71: BenchmarkSupportTest.WritersRejectAggregateLatencySampleCountOverflow ...................   Passed    0.01 sec
      Start 72: BenchmarkSupportTest.WritersRejectPositiveWorkWithZeroElapsedTime
72/88 Test #72: BenchmarkSupportTest.WritersRejectPositiveWorkWithZeroElapsedTime .......................   Passed    0.01 sec
      Start 73: BenchmarkSupportTest.WritersRejectInconsistentZeroWorkZeroTime
73/88 Test #73: BenchmarkSupportTest.WritersRejectInconsistentZeroWorkZeroTime ..........................   Passed    0.01 sec
      Start 74: BenchmarkSupportTest.WritersAllowConsistentZeroWorkZeroTime
74/88 Test #74: BenchmarkSupportTest.WritersAllowConsistentZeroWorkZeroTime .............................   Passed    0.01 sec
      Start 75: BenchmarkSupportTest.UsesExactIntegerThroughputTargetAtUint64Boundary
75/88 Test #75: BenchmarkSupportTest.UsesExactIntegerThroughputTargetAtUint64Boundary ...................   Passed    0.01 sec
      Start 76: BenchmarkSupportTest.SummarizesTheValidatedAggregateUsedByReports
76/88 Test #76: BenchmarkSupportTest.SummarizesTheValidatedAggregateUsedByReports .......................   Passed    0.01 sec
      Start 77: BenchmarkSupportTest.SummaryRejectsMalformedRawEvidence
77/88 Test #77: BenchmarkSupportTest.SummaryRejectsMalformedRawEvidence .................................   Passed    0.01 sec
      Start 78: BenchmarkSupportTest.SharedReportsAllowZeroEngineClassCounters
78/88 Test #78: BenchmarkSupportTest.SharedReportsAllowZeroEngineClassCounters ..........................   Passed    0.01 sec
      Start 79: BenchmarkSupportTest.RejectsReportStatusesThatDisagreeWithPerRunEvidence
79/88 Test #79: BenchmarkSupportTest.RejectsReportStatusesThatDisagreeWithPerRunEvidence ................   Passed    0.02 sec
      Start 80: BenchmarkSupportTest.DerivesReconciliationFromEveryRawRunEquation
80/88 Test #80: BenchmarkSupportTest.DerivesReconciliationFromEveryRawRunEquation .......................   Passed    0.01 sec
      Start 81: BenchmarkSupportTest.DerivesInvariantFailureFromEveryRun
81/88 Test #81: BenchmarkSupportTest.DerivesInvariantFailureFromEveryRun ................................   Passed    0.01 sec
      Start 82: BenchmarkSupportTest.CapturesNamedBuildEnvironment
82/88 Test #82: BenchmarkSupportTest.CapturesNamedBuildEnvironment ......................................   Passed    0.01 sec
      Start 83: BenchmarkSupportTest.WritesEscapedReconciledJsonAndEquivalentMarkdownFromRawRuns
83/88 Test #83: BenchmarkSupportTest.WritesEscapedReconciledJsonAndEquivalentMarkdownFromRawRuns ........   Passed    0.01 sec
      Start 84: BenchmarkSupportTest.WritesPerRunCorrectnessEvidence
84/88 Test #84: BenchmarkSupportTest.WritesPerRunCorrectnessEvidence ....................................   Passed    0.02 sec
      Start 85: BenchmarkSupportTest.RecomputesStrictTargetFailuresFromChangedRawRuns
85/88 Test #85: BenchmarkSupportTest.RecomputesStrictTargetFailuresFromChangedRawRuns ...................   Passed    0.02 sec
      Start 90: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract
86/88 Test #90: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract .......................   Passed    0.01 sec
      Start 91: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities
87/88 Test #91: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities .................................   Passed    0.01 sec
      Start 92: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata
88/88 Test #92: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata .....................................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 88

Label Time Summary:
concurrency    =   0.29 sec*proc (9 tests)
invariant      =   0.05 sec*proc (2 tests)
replay         =   1.12 sec*proc (15 tests)
unit           =   4.39 sec*proc (62 tests)

Total Test time (real) =   5.96 sec
```

### TSan Replay/Concurrency CTest

```text
Internal ctest changing into directory: /workspace/build/linux/tsan
Test project /workspace/build/linux/tsan
      Start 30: ParserTest.ParsesEveryValidShape
 1/24 Test #30: ParserTest.ParsesEveryValidShape ........................................................   Passed    0.01 sec
      Start 31: ParserTest.ReportsAppliedForSyntacticallyValidInput
 2/24 Test #31: ParserTest.ReportsAppliedForSyntacticallyValidInput .....................................   Passed    0.01 sec
      Start 32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens
 3/24 Test #32: ParserTest.RequiresExactFieldCountsAndCompleteNumericTokens .............................   Passed    0.01 sec
      Start 33: ParserTest.RejectsOutOfRangeIntegers
 4/24 Test #33: ParserTest.RejectsOutOfRangeIntegers ....................................................   Passed    0.01 sec
      Start 34: ParserTest.HashesOriginalMalformedBytesAndLineNumber
 5/24 Test #34: ParserTest.HashesOriginalMalformedBytesAndLineNumber ....................................   Passed    0.01 sec
      Start 35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers
 6/24 Test #35: ParserTest.StreamSkipsCommentsAndPreservesPhysicalLineNumbers ...........................   Passed    0.01 sec
      Start 36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap
 7/24 Test #36: ReplayTest.AppliesSequencePolicyWithoutMutatingForMalformedOrGap ........................   Passed    0.01 sec
      Start 37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating
 8/24 Test #37: ReplayTest.RejectsSequenceMismatchWithoutAdvancingOrMutating ............................   Passed    0.01 sec
      Start 38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating
 9/24 Test #38: ReplayTest.RejectsInvalidGapsWithoutAdvancingOrMutating .................................   Passed    0.01 sec
      Start 39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence
10/24 Test #39: ReplayTest.SequenceValidBookRejectionConsumesOneSequence ................................   Passed    0.01 sec
      Start 40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions
11/24 Test #40: ReplayTest.MatchingTradesAreCapturedAndCountedAsExecutions ..............................   Passed    0.01 sec
      Start 41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed
12/24 Test #41: ReplayTest.FinalDigestIncludesQuoteStateAndSeed .........................................   Passed    0.01 sec
      Start 42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport
13/24 Test #42: ReplayTest.RepeatedReplayProducesByteIdenticalCompleteReport ............................   Passed    0.01 sec
      Start 43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically
14/24 Test #43: ReplayTest.FixtureCoversEveryEventTypeAndReplaysDeterministically .......................   Passed    0.69 sec
      Start 44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections
15/24 Test #44: ReplayCliTest.WritesReportAndTreatsMalformedRecordsAsExpectedRejections .................   Passed    0.70 sec
      Start 56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain
16/24 Test #56: QueueConcurrencyTest.CompletionObservationRetriesPopBeforeDeclaringDrain ................   Passed    0.01 sec
      Start 57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo
17/24 Test #57: QueueConcurrencyTest.SpscAcquireReleasePreservesExactFifo ...............................   Passed    0.03 sec
      Start 58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo
18/24 Test #58: QueueConcurrencyTest.SpscSequentiallyConsistentPreservesExactFifo .......................   Passed    0.05 sec
      Start 59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder
19/24 Test #59: QueueConcurrencyTest.MpscAcquireReleaseDeliversEachPayloadOnceInProducerOrder ...........   Passed    2.79 sec
      Start 60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder
20/24 Test #60: QueueConcurrencyTest.MpscSequentiallyConsistentDeliversEachPayloadOnceInProducerOrder ...   Passed    0.17 sec
      Start 61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder
21/24 Test #61: QueueConcurrencyTest.FourProducerMutexDeliversEachPayloadOnceInProducerOrder ............   Passed    0.82 sec
      Start 90: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract
22/24 Test #90: QueueUnitConcurrency.AllVariantsHaveSameBoundedWraparoundContract .......................   Passed    0.01 sec
      Start 91: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities
23/24 Test #91: QueueUnitConcurrency.AllVariantsRejectInvalidCapacities .................................   Passed    0.01 sec
      Start 92: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata
24/24 Test #92: QueueUnitConcurrency.ReportsRuntimeLockFreeMetadata .....................................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 24

Label Time Summary:
concurrency    =   3.91 sec*proc (9 tests)
replay         =   1.52 sec*proc (15 tests)

Total Test time (real) =   5.46 sec
```

### Release Benchmark Smoke CTest

```text
Internal ctest changing into directory: /workspace/build/linux/release
Test project /workspace/build/linux/release
    Start 87: EngineBenchmarkSmokeTest.ProcessesContinuousWarmupAndMeasuredStream
1/4 Test #87: EngineBenchmarkSmokeTest.ProcessesContinuousWarmupAndMeasuredStream .......   Passed    0.01 sec
    Start 88: EngineBenchmarkSmokeTest.RequiresMatchTradesInAdditionToAllInputClasses
2/4 Test #88: EngineBenchmarkSmokeTest.RequiresMatchTradesInAdditionToAllInputClasses ...   Passed    0.00 sec
    Start 89: QueueBenchmarkSmokeTest.ReconcilesSixComparableQueueVariants
3/4 Test #89: QueueBenchmarkSmokeTest.ReconcilesSixComparableQueueVariants ..............   Passed    0.13 sec
    Start 90: QueueBenchmarkRunnerTest.RunsSixComparableVariants
4/4 Test #90: QueueBenchmarkRunnerTest.RunsSixComparableVariants ........................   Passed    0.05 sec

100% tests passed, 0 tests failed out of 4

Label Time Summary:
benchmark_smoke    =   0.20 sec*proc (4 tests)

Total Test time (real) =   0.22 sec
```

## Commands and Exit Codes

Host bind-mount paths were normalized to `<repository-root>` for publication;
replace the placeholder with an absolute checkout path when reproducing.

```bash
docker build --tag matching-engine-ubuntu:24.04 --file Dockerfile .
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c clang++\ --version
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --fresh\ -S\ /workspace\ -B\ /workspace/build/linux/debug\ -DCMAKE_BUILD_TYPE=Debug\ -DCMAKE_CXX_COMPILER=clang++\ -DBUILD_TESTING=ON\ -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF\ -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF\ -DMATCHING_ENGINE_ENABLE_TSAN=OFF
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --build\ /workspace/build/linux/debug\ --parallel
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c ctest\ --test-dir\ /workspace/build/linux/debug\ --output-on-failure
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --fresh\ -S\ /workspace\ -B\ /workspace/build/linux/asan\ -DCMAKE_BUILD_TYPE=Debug\ -DCMAKE_CXX_COMPILER=clang++\ -DBUILD_TESTING=ON\ -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF\ -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=ON\ -DMATCHING_ENGINE_ENABLE_TSAN=OFF
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --build\ /workspace/build/linux/asan\ --parallel
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c ASAN_OPTIONS=halt_on_error=1\ UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1\ ctest\ --test-dir\ /workspace/build/linux/asan\ --output-on-failure\ -LE\ \"allocation\|benchmark_smoke\"
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --fresh\ -S\ /workspace\ -B\ /workspace/build/linux/tsan\ -DCMAKE_BUILD_TYPE=Debug\ -DCMAKE_CXX_COMPILER=clang++\ -DBUILD_TESTING=ON\ -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF\ -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF\ -DMATCHING_ENGINE_ENABLE_TSAN=ON
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --build\ /workspace/build/linux/tsan\ --parallel
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c TSAN_OPTIONS=halt_on_error=1\ ctest\ --test-dir\ /workspace/build/linux/tsan\ --output-on-failure\ -L\ \"concurrency\|replay\"\ -LE\ \"allocation\|benchmark_smoke\"
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --fresh\ -S\ /workspace\ -B\ /workspace/build/linux/release\ -DCMAKE_BUILD_TYPE=Release\ -DCMAKE_CXX_COMPILER=clang++\ -DBUILD_TESTING=ON\ -DMATCHING_ENGINE_BUILD_BENCHMARKS=OFF\ -DMATCHING_ENGINE_ENABLE_ASAN_UBSAN=OFF\ -DMATCHING_ENGINE_ENABLE_TSAN=OFF
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c cmake\ --build\ /workspace/build/linux/release\ --parallel
```

Exit code: `0`

```bash
docker run --rm --mount type=bind\,src=<repository-root>\,dst=/workspace\,readonly --mount type=bind\,src=<repository-root>/build/linux\,dst=/workspace/build/linux --mount type=bind\,src=<repository-root>/reports/linux\,dst=/workspace/reports/linux matching-engine-ubuntu:24.04 bash -c ctest\ --test-dir\ /workspace/build/linux/release\ --output-on-failure\ -L\ benchmark_smoke
```

Exit code: `0`
