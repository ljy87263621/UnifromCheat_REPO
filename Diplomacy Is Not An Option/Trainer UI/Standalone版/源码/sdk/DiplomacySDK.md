# Diplomacy Is Not An Option Mono SDK Dump

- Process: `Diplomacy is Not an Option.exe`
- Collector: `Cheat Engine MonoDataCollector`
- Generated at UTC: `2026-07-06T09:42:13Z`
- Images: `1`
- Classes: `4921`
- Focus classes: `692`

## Current ResourceState Layout

| Field | Offset | Client meaning |
| --- | ---: | --- |
| foodValue | 0x00 | Food |
| foodMaxValue | 0x04 | Food cap |
| woodValue | 0x08 | Wood |
| stoneValue | 0x0C | Stone |
| ironValue | 0x10 | Iron |
| moneyValue | 0x14 | Coin |
| soulsValue | 0x18 | Crystal |

## Focus Classes

### ResourceExchangeView

Fields:
- `Resource` `0x20` `Utility.EnumsStorage.ResourceType`
- `SellToggle` `0x10` `MarketToggle`
- `BuyToggle` `0x18` `MarketToggle`

Methods:
- `.ctor`

### Utility.BuildingProcessVisualsUtility

Fields:
- `_innerAnimatorBufferRO` `0x10` `Unity.Entities.BufferFromEntity<Components.InnerAnimator>`
- `_innerParticleBufferRO` `0x38` `Unity.Entities.BufferFromEntity<Components.InnerParticle>`
- `_buildingProcessVisualStateRO` `0x60` `Unity.Entities.ComponentDataFromEntity<Components.BuildingProcessVisualState>`
- `_inConstructionDataRO` `0x80` `Unity.Entities.ComponentDataFromEntity<Components.RawComponents.InConstruction>`
- `_disabledDataRO` `0xA0` `Unity.Entities.ComponentDataFromEntity<Unity.Entities.Disabled>`
- `_elapsedTime` `0xC0` `System.Single`

Methods:
- `Disable` `Unity.Entities.Entity,Unity.Entities.EntityCommandBuffer/ParallelWriter,int,bool`
- `Disable` `Unity.Entities.Entity,Unity.Entities.EntityCommandBuffer,bool,bool`
- `Enable` `Unity.Entities.Entity,Unity.Entities.EntityCommandBuffer/ParallelWriter,int,bool`
- `Enable` `Unity.Entities.Entity,Unity.Entities.EntityCommandBuffer,bool`
- `Initialize` `Unity.Entities.SystemBase`

### Utility.ConstructionCellTypeConverter

### Utility.ResourceTypeConverter

### Utility.UnitGameStateConverter

### Utility.BuildingGameStateConverter

### Utility.RayGameStateConverter

### Utility.FoundCountForBuilding

### Utility.ResearchAffectUtility`3

### Utility.BuildingEdgeUtility

### Utility.ResourceStatData

### Utility.QueryBuilder

### BuildingRayCastJob

### BuildingThirdPersonRayCastJob

### Utility.ResourcesStatisticPlot

### Utility.ResourcesContainer

### Utility.ResourcesChangeTracker

### Utility.ResourceChangeResult

### Utility.ResourceUtility

### CurrentResourceEntityContainer

### BeginResourceUpdatesJob

### CalculateResourceChanges

### GatherStoragesData

### UpdateResourceStorages

### ApplyResourceChanges

### CollectResourceStatJob

### ResourceChanges

### Utility.ResourcesSaveData

### Utility.ResourceSourcesSaveData

### Utility.ResourceSourcePairsSaveData

### Utility.CitizenSaveData

### Utility.BuildingSaveData

### Utility.ResearchSaveData

### Utility.BuilderSaveData

### Utility.WoodcutterSaveData

### Utility.TreeSaveData

### Utility.EnemyCitizensSaveData

### Utility.PickableResourcesSaveData

### Utility.ResourcesDeliveredSaveData

### Utility.ResourcesStatisticSaveData

### Utility.GhostCitizenReferenceSaveData

### Utility.EnemyCitizenInterestPointSaveData

### PopulateSpatialMapBuildingBoundJob

### GatherRegionsForRebuildJob

### Utility.NativeContainers.BuildingCacheContainer

### Utility.NativeContainers.ResearchContainer

### Utility.NativeContainers.ResourceStatContainer

### BuildUniqueJob

### Utility.Jobs.UpdateGameStateJob

### Utility.InterfacesStorage.IResourceReserve

### Utility.InterfacesStorage.IResourceStorage

### Utility.InterfacesStorage.IUserUIResource

### Utility.InterfacesStorage.IGatherableResource

### Utility.InterfacesStorage.IResearchAffectProvider`1

### Utility.InterfacesStorage.IResearchEffect`1

### Utility.InterfacesStorage.IResearch`1

### Utility.InterfacesStorage.ISkillResearchEffect`1

### Utility.InterfacesStorage.ISkillResearch`1

### Utility.InterfacesStorage.IObjectResearch`1

### Utility.EnumsStorage.ResourceType

### Utility.EnumsStorage.ResourceSourceType

### Utility.EnumsStorage.CitizenType

### Utility.EnumsStorage.BuildingAuraType

### Utility.EnumsStorage.ConstructionHelperType

### Utility.EnumsStorage.ConstructionCellType

### Utility.EnumsStorage.SelectBuildingType

### Utility.EnumsStorage.BuildingWorkerActionType

### Utility.EnumsStorage.BuildingWorkerRadiusActionType

### Utility.EnumsStorage.BuildingType

### Utility.EnumsStorage.ConstructionState

### Utility.EnumsStorage.BuildingSize

### Utility.EnumsStorage.SelectedUnitGameState

### Utility.EnumsStorage.SelectedBuildingGameState

### Utility.EnumsStorage.RayGameState

### Builder

### UI.ResearchHint

### UI.ResourcesPanelUndead

### UI.ResourcesStatisticContainer

### UI.UndeadResourcesStatisticContainer

### UI.Utility.ContentRebuildTracker

### UI.HelpersStorage.ContentRebuilder

### UI.Research.ResearchCloseButton

### UI.Research.ResearchCurrentItem

### UI.Research.ResearchIndicator

### UI.Research.ResearchIndicatorHint

### UI.Research.ResearchInfoPanel

### UI.Research.ResearchItemBehaviour

### UI.Research.ResearchOwner

### UI.Research.ResearchOwnerHintable

### UI.Research.ResearchOwnerStateType

### UI.Research.ResearchPanel

### UI.Research.ResearchPanelSpawner

### UI.Research.ResearchState

### UI.Sandbox.SandboxResourceButton

### UI.MapEditor.MapEditorResourcesPanel

### UI.ControlTips.ConstructionControlTips

### UI.ControlTips.CopyBuildingTips

### UI.ControlTips.SectionConstructionControlTips

### UI.ControlTips.TrapConstructionControlTips

### UI.CampaignTreeBranch.TreePathItem

### UI.New.CustomResourcePanel

### UI.New.ResourcesPanel

### ProcessCopyBuildingTriggerJob

### AutoRepair_Per_Building_Job

### Systems.BuildingModifiersSystem

### Building_Affectors_Clear_Job_Job

### Building_Modifiers_Houses_Clear_Job_Job

### Building_MaxHousematesModifiers_Houses_Clear_Job_Job

### Building_Modifiers_Clear_Job_Job

### Building_ArmyLimiterModifiers_Clear_Job_Job

### BuildingModifiersSystem_LambdaJob_6_Job

### BuildingModifiersSystem_LambdaJob_7_Job

### BuildingModifiersSystem_LambdaJob_8_Job

### Systems.BuildingPlacementSystem

### BuildingPlacementSystem_LambdaJob_0_Job

### BuildingPlacementSystem_LambdaJob_1_Job

### BuildingPlacementSystem_LambdaJob_2_Job

### BuildingPlacementSystem_LambdaJob_3_Job

### Systems.BuildingsCurseStateCheckSystem

### BuildingsCurseGroundCheckJob

### Systems.BuildingsDestroyer

### BuildingDestroyJob

### Systems.CitizensFearSystem

### UnemployedCitizensFearJob

### CitizensFearSystem_LambdaJob_0_Job

### CitizensFearSystem_LambdaJob_1_Job

### Systems.ConstructionHelpersTrackSystem

### ConstructionHelpersTrackSystem_LambdaJob_0_Job

### ConstructionHelpersTrackSystem_LambdaJob_1_Job

### ConstructionHelpersTrackSystem_LambdaJob_2_Job

### Systems.DayCycleSystem

### DayCycleSystem_LambdaJob_0_Job

### ColdDisasterDayStartProcessJob

### ProcessColdCitizens

### HospitalGatherInfoJob

### DiseaseCitizensToHealJob

### Systems.EnemyCitizenSimulationSystem

### EnemyCitizenSimulationUtility

### SpawnEnemyCitizensJob

### BuildPointsOfInterestsJob

### EnemyCitizensTargetingJob

### EnemyCitizensFearJob

### CalculateResourceChangesJob

### ProcessCitizensToHungryJob

### ProcessHungryCitizensJob

### ProcessFirstDeathInDay

### MoveSystem_build_spike_traps_map_Job

### SelectQueryBuilder

### BuildingSearchItem

### SearchNextBuildingJob

### ApplySearchNextBuildingJob

### MultiSelectBuildingJob

### GatherAlivePathKeys

### GatherDeprecatedIds

### GatherDeprecatedPairs

### GatherRequestJob

### Systems.PeoplePopulationSystem

### HandleEvictedCitizensJob

### PeopleAveragePopulationJob

### PeopleFinalizePopulationJob
