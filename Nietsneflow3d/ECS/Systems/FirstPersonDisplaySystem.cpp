#include "FirstPersonDisplaySystem.hpp"
#include "Level.hpp"
#include <CollisionUtils.hpp>
#include <PhysicalEngine.hpp>
#include <ECS/Components/VisionComponent.hpp>
#include <ECS/Components/GeneralCollisionComponent.hpp>
#include <ECS/Components/MapCoordComponent.hpp>
#include <ECS/Components/PositionVertexComponent.hpp>
#include <ECS/Components/RectangleCollisionComponent.hpp>
#include <ECS/Components/MoveableComponent.hpp>
#include <ECS/Components/SpriteTextureComponent.hpp>
#include <ECS/Components/FPSVisibleStaticElementComponent.hpp>
#include <ECS/Components/CircleCollisionComponent.hpp>
#include <ECS/Components/DoorComponent.hpp>
#include <ECS/Components/PlayerConfComponent.hpp>
#include <ECS/Components/ImpactShotComponent.hpp>
#include <ECS/Components/ShotConfComponent.hpp>
#include <ECS/Components/MapCoordComponent.hpp>
#include <ECS/Components/EnemyConfComponent.hpp>
#include <ECS/Systems/ColorDisplaySystem.hpp>
#include <PictureData.hpp>
#include <cmath>

//===================================================================
FirstPersonDisplaySystem::FirstPersonDisplaySystem(NewComponentManager &newComponentManager) :
    m_newComponentManager(newComponentManager),
    m_componentsContainer(m_newComponentManager.getComponentsContainer()),
    m_groundTiledTextVertice(Shader_e::COLORED_TEXTURE_S),
    m_ceilingTiledVertice(Shader_e::COLORED_TEXTURE_S)
{
    setUsedComponents();
}

//===================================================================
void FirstPersonDisplaySystem::setUsedComponents()
{
    bAddComponentToSystem(Components_e::VISION_COMPONENT);
}

//===================================================================
void FirstPersonDisplaySystem::execSystem()
{
    System::execSystem();
    confCompVertexMemEntities();
    drawVertex();
    drawPlayerColorEffects();
}

//===================================================================
void FirstPersonDisplaySystem::drawPlayerColorEffects()
{
    OptUint_t compNum = m_newComponentManager.getComponentEmplacement(m_playerEntity, Components_e::PLAYER_CONF_COMPONENT);
    assert(compNum);
    PlayerConfComponent &playerConfComp = m_componentsContainer.m_vectPlayerConfComp[*compNum];
    for(uint32_t i = 0; i < mVectNumEntity.size(); ++i)
    {
        if(playerConfComp.m_takeDamage)
        {
            mptrSystemManager->searchSystemByType<ColorDisplaySystem>(
                        static_cast<uint32_t>(Systems_e::COLOR_DISPLAY_SYSTEM))->drawVisibleDamage();
            playerConfComp.m_takeDamage = false;
        }
        if(playerConfComp.m_pickItem)
        {
            mptrSystemManager->searchSystemByType<ColorDisplaySystem>(
                        static_cast<uint32_t>(Systems_e::COLOR_DISPLAY_SYSTEM))->drawVisiblePickUpObject();
            playerConfComp.m_pickItem = false;
        }
        if(playerConfComp.m_insideWall)
        {
            mptrSystemManager->searchSystemByType<ColorDisplaySystem>(
                        static_cast<uint32_t>(Systems_e::COLOR_DISPLAY_SYSTEM))->drawScratchWall();
        }
    }
}

//===================================================================
void FirstPersonDisplaySystem::confCompVertexMemEntities()
{
    m_numVertexToDraw.resize(mVectNumEntity.size());
    //treat one player
    uint32_t toRemove = 0;
    uint32_t numIteration;
    OptUint_t numCom;
    float playerRadiantAngle;
    for(uint32_t i = 0; i < mVectNumEntity.size(); ++i)
    {
        numIteration = 0;
        numCom = m_newComponentManager.getComponentEmplacement(mVectNumEntity[i], Components_e::VISION_COMPONENT);
        assert(numCom);
        VisionComponent &visionComp = m_componentsContainer.m_vectVisionComp[*numCom];
        numCom = m_newComponentManager.getComponentEmplacement(mVectNumEntity[i], Components_e::MOVEABLE_COMPONENT);
        assert(numCom);
        MoveableComponent &moveComp = m_componentsContainer.m_vectMoveableComp[*numCom];
        numCom = m_newComponentManager.getComponentEmplacement(mVectNumEntity[i], Components_e::MAP_COORD_COMPONENT);
        assert(numCom);
        MapCoordComponent &mapCompA = m_componentsContainer.m_vectMapCoordComp[*numCom];
        toRemove = 0;
        m_numVertexToDraw[i] = visionComp.m_vectVisibleEntities.size();
        m_entitiesNumMem.clear();
        m_memDoorDistance.clear();
        playerRadiantAngle = getRadiantAngle(moveComp.m_degreeOrientation);
        m_currentPlayerDir = {std::cos(playerRadiantAngle), -std::sin(playerRadiantAngle)};
        //if scratch continue
        if(rayCasting(mVectNumEntity[i]))
        {
            continue;
        }
        if(m_groundCeilingSimpleTextureActive)
        {
            confSimpleTextVertexGroundCeiling(moveComp.m_degreeOrientation);
            writeSimpleTextVertexGroundCeiling();
        }
        m_memWallEntityDistances.clear();
        //draw wall and door
        buildRaycastingGroups();
        for(uint32_t i = 0; i < m_raycastingGroups.size(); ++i, ++numIteration)
        {
            writeVertexWallDoorRaycasting(m_raycastingGroups[i], numIteration);
        }
        ++numIteration;
        //Draw simple element
        for(uint32_t j = 0; j < m_numVertexToDraw[i]; ++j, ++numIteration)
        {
            numCom = m_newComponentManager.getComponentEmplacement(visionComp.m_vectVisibleEntities[j].first, Components_e::GENERAL_COLLISION_COMPONENT);
            assert(numCom);
            GeneralCollisionComponent &genCollComp = m_componentsContainer.m_vectGeneralCollisionComp[*numCom];
            numCom = m_newComponentManager.getComponentEmplacement(visionComp.m_vectVisibleEntities[j].first, Components_e::MAP_COORD_COMPONENT);
            assert(numCom);
            MapCoordComponent &mapCompB = m_componentsContainer.m_vectMapCoordComp[*numCom];
            if(genCollComp.m_active)
            {
                treatDisplayEntity(genCollComp, mapCompA, mapCompB, visionComp, toRemove, moveComp.m_degreeOrientation, numIteration, j);
            }
        }
        //draw dynamic element
        m_numVertexToDraw[i] -= toRemove;
    }
}

//===================================================================
void FirstPersonDisplaySystem::confSimpleTextVertexGroundCeiling(float observerAngle)
{
    OptUint_t numCom;
    float midPos = std::fmod(observerAngle, 120.0f) / 60.0f - 1.0f, leftPos = midPos - 2.0f, rightPos = midPos + 2.0f;
    if(m_groundSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundSimpleTextBackground, Components_e::POSITION_VERTEX_COMPONENT);
        assert(numCom);
        PositionVertexComponent &posComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
        posComp.m_vertex[0].first = leftPos;
        posComp.m_vertex[3].first = leftPos;
        posComp.m_vertex[1].first = midPos;
        posComp.m_vertex[2].first = midPos;
        posComp.m_vertex[4].first = rightPos;
        posComp.m_vertex[5].first = rightPos;
    }
    if(m_ceilingSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingSimpleTextBackground, Components_e::POSITION_VERTEX_COMPONENT);
        assert(numCom);
        PositionVertexComponent &posComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
        posComp.m_vertex[0].first = leftPos;
        posComp.m_vertex[3].first = leftPos;
        posComp.m_vertex[1].first = midPos;
        posComp.m_vertex[2].first = midPos;
        posComp.m_vertex[4].first = rightPos;
        posComp.m_vertex[5].first = rightPos;
    }
}

//===================================================================
void FirstPersonDisplaySystem::writeSimpleTextVertexGroundCeiling()
{
    OptUint_t numCom;
    if(m_groundSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundSimpleTextBackground, Components_e::POSITION_VERTEX_COMPONENT);
        assert(numCom);
        PositionVertexComponent &posComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundSimpleTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        m_groundSimpleTextVertice.clear();
        m_groundSimpleTextVertice.loadVertexStandartTextureComponent(posComp, spriteComp);
    }
    if(m_ceilingSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingSimpleTextBackground, Components_e::POSITION_VERTEX_COMPONENT);
        assert(numCom);
        PositionVertexComponent &posComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingSimpleTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        m_ceilingSimpleVertice.clear();
        m_ceilingSimpleVertice.loadVertexStandartTextureComponent(posComp, spriteComp);
    }
}

//===================================================================
void FirstPersonDisplaySystem::writeVertexWallDoorRaycasting(const pairRaycastingData_t &entityData, uint32_t numIteration)
{
    VerticesData &vertex = getClearedVertice(numIteration);
    OptUint_t numCom = m_newComponentManager.getComponentEmplacement(entityData.first, Components_e::SPRITE_TEXTURE_COMPONENT);
    assert(numCom);
    SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
    float distance = vertex.loadRaycastingEntity(spriteComp, entityData.second);
    m_memWallEntityDistances.insert({entityData.first, distance});
    numCom = m_newComponentManager.getComponentEmplacement(entityData.first, Components_e::DOOR_COMPONENT);
    if(numCom)
    {
        m_memDoorDistance.insert({entityData.first, distance});
    }
    m_entitiesNumMem.insert(EntityData(distance, spriteComp.m_spriteData->m_textureNum, numIteration));
}


//===================================================================
void FirstPersonDisplaySystem::treatDisplayEntity(GeneralCollisionComponent &genCollComp, MapCoordComponent &mapCompA,
                                                  MapCoordComponent &mapCompB, VisionComponent &visionComp,
                                                  uint32_t &toRemove, float degreeObserverAngle, uint32_t numIteration, uint32_t currentNormal)
{
    uint32_t numEntity = visionComp.m_vectVisibleEntities[currentNormal].first;
    assert(visionComp.m_vectVisibleEntities.size() > currentNormal);
    PairFloat_t centerPosB = getCenterPosition(mapCompB, genCollComp, numEntity);
    float cameraDistance = getCameraDistanceOptimized(mapCompA.m_absoluteMapPositionPX, mapCompB.m_absoluteMapPositionPX, m_currentPlayerDir.first, m_currentPlayerDir.second);
    float displayDistance = cameraDistance;
    if(cameraDistance > visionComp.m_distanceVisibility)
    {
        ++toRemove;
        return;
    }
    float trigoAngle = getTrigoAngle(mapCompA.m_absoluteMapPositionPX, centerPosB);
    //get lateral pos from angle
    float lateralPos = getLateralAngle(degreeObserverAngle, trigoAngle);
    //quickfix
    if(genCollComp.m_tagA != CollisionTag_e::ENEMY_CT &&
            genCollComp.m_tagA != CollisionTag_e::BULLET_ENEMY_CT &&
            genCollComp.m_tagA != CollisionTag_e::BULLET_PLAYER_CT &&
            genCollComp.m_tagA != CollisionTag_e::IMPACT_CT &&
            genCollComp.m_tagA != CollisionTag_e::STATIC_SET_CT && cameraDistance < MIN_DISTANCE_RAYCAST)
    {
        return;
    }
    float distanceBrut = getDistance(mapCompA.m_absoluteMapPositionPX, mapCompB.m_absoluteMapPositionPX);
    if(genCollComp.m_tagA == CollisionTag_e::BULLET_PLAYER_CT && distanceBrut < 15.0f)
    {
        OptUint_t numCom = m_newComponentManager.getComponentEmplacement(visionComp.m_vectVisibleEntities[currentNormal].first, Components_e::SHOT_CONF_COMPONENT);
        assert(numCom);
        ShotConfComponent &shotComp = m_componentsContainer.m_vectShotConfComp[*numCom];
        if(!shotComp.m_destructPhase)
        {
            return;
        }
    }
    if(!confNormalEntityVertex(visionComp.m_vectVisibleEntities[currentNormal], genCollComp.m_tagA, lateralPos, cameraDistance, distanceBrut))
    {
        return;
    }
    fillVertexFromEntity(numEntity, numIteration, displayDistance);
}

//===================================================================
bool FirstPersonDisplaySystem::elementBehindDoor(const ElementRaycast &elementCase, const MapCoordComponent &mapComp)
{
    if(m_memDoorDistance.find(elementCase.m_numEntity) != m_memDoorDistance.end())
    {
        OptUint_t numCom = m_newComponentManager.getComponentEmplacement(elementCase.m_numEntity, Components_e::DOOR_COMPONENT);
        assert(numCom);
        DoorComponent &doorComp = m_componentsContainer.m_vectDoorComp[*numCom];
        float m_lateralMod = std::fmod(mapComp.m_absoluteMapPositionPX.second, LEVEL_TILE_SIZE_PX);
        if(!doorComp.m_vertical)
        {
            if((m_currentPlayerDir.second > EPSILON_FLOAT) == (m_lateralMod < LEVEL_HALF_TILE_SIZE_PX))
            {
                return true;
            }
        }
        else
        {
            float m_verticalMod = std::fmod(mapComp.m_absoluteMapPositionPX.first, LEVEL_TILE_SIZE_PX);
            if((m_currentPlayerDir.first > EPSILON_FLOAT) == (m_verticalMod > LEVEL_HALF_TILE_SIZE_PX))
            {
                return true;
            }
        }
    }
    return false;
}

//===================================================================
float getDoorDistance(const MapCoordComponent *mapCompCamera, const MapCoordComponent *mapCompDoor, const DoorComponent *doorComp)
{
    PairFloat_t refPointA = getAbsolutePosition(mapCompDoor->m_coord);
    float latPosDoor = refPointA.first,
            vertPosDoor = refPointA.second,
            latPosCamera = mapCompCamera->m_absoluteMapPositionPX.first,
            vertPosCamera = mapCompCamera->m_absoluteMapPositionPX.second;
    if(doorComp->m_vertical)
    {
        //RIGHT
        if(latPosCamera > latPosDoor + LEVEL_TILE_SIZE_PX)
        {
            refPointA.first += LEVEL_TILE_SIZE_PX;
            //UP
            if(vertPosCamera < refPointA.second)
            {
                refPointA.second -= LEVEL_TILE_SIZE_PX;
            }
            //DOWN
            else if(vertPosCamera > refPointA.second + LEVEL_TILE_SIZE_PX)
            {
                refPointA.second += LEVEL_TILE_SIZE_PX;
            }
            //MID
            else
            {
                return getMiddleDoorDistance(mapCompCamera->m_absoluteMapPositionPX,
                                             refPointA, doorComp->m_vertical);
            }
            return getDistance(mapCompCamera->m_absoluteMapPositionPX, refPointA) + 0.1f;
        }
        //LEFT
        else if(latPosCamera < latPosDoor)
        {
            //DOWN
            if(vertPosCamera > refPointA.second + LEVEL_TILE_SIZE_PX)
            {
                refPointA.second += LEVEL_TILE_SIZE_PX * 2.0f;
            }
            //MID
            else if(!(vertPosCamera < refPointA.second))
            {
                return getMiddleDoorDistance(mapCompCamera->m_absoluteMapPositionPX,
                                             refPointA, doorComp->m_vertical);
            }
            return getDistance(mapCompCamera->m_absoluteMapPositionPX, refPointA) + 0.1f;
        }
    }
    //LATERAL
    else
    {
        //UP
        if(vertPosCamera < vertPosDoor)
        {
            //LEFT
            if(latPosCamera < latPosDoor)
            {
                refPointA.first -= LEVEL_TILE_SIZE_PX;
            }
            //RIGHT
            else if(latPosCamera > latPosDoor + LEVEL_TILE_SIZE_PX)
            {
                refPointA.first += LEVEL_TILE_SIZE_PX;
            }
            //MID
            else
            {
                return getMiddleDoorDistance(mapCompCamera->m_absoluteMapPositionPX,
                                             refPointA, doorComp->m_vertical);
            }
            return getDistance(mapCompCamera->m_absoluteMapPositionPX, refPointA) + 0.1f;
        }
        //DOWN
        else if(vertPosCamera > vertPosDoor + LEVEL_TILE_SIZE_PX)
        {
            refPointA.second += LEVEL_TILE_SIZE_PX;
            //RIGHT
            if(latPosCamera > latPosDoor + LEVEL_TILE_SIZE_PX)
            {
                refPointA.first += LEVEL_TILE_SIZE_PX * 2.0f;
            }
            //MID
            else if(!(latPosCamera < latPosDoor))
            {
                return getMiddleDoorDistance(mapCompCamera->m_absoluteMapPositionPX,
                                             refPointA, doorComp->m_vertical);
            }
            return getDistance(mapCompCamera->m_absoluteMapPositionPX, refPointA) + 0.1f;
        }
    }
    return getDistance(mapCompCamera->m_absoluteMapPositionPX, refPointA);
}

//===================================================================
float getMiddleDoorDistance(const PairFloat_t &camera, const PairFloat_t &element, bool vertical)
{
    PairFloat_t refPointB = element;
    if(vertical)
    {
        refPointB.second += LEVEL_TILE_SIZE_PX;
    }
    else
    {
        refPointB.first += LEVEL_TILE_SIZE_PX;
    }
    float distA = getDistance(camera, element),
    distB = getDistance(camera, refPointB);
    return std::min(distA, distB) - 0.1f;
}

//===================================================================
float getLateralAngle(float centerAngleVision, float trigoAngle)
{
    float result = centerAngleVision - trigoAngle;
    if(result > 180.0f)
    {
        result -= 360.0f;
    }
    if(result < -180.0f)
    {
        result += 360.0f;
    }
    return std::tan(getRadiantAngle(result)) / std::tan(getRadiantAngle(HALF_CONE_VISION));
}

//===================================================================
void removeSecondRect(PairFloat_t absolPos[], float distance[], uint32_t &distanceToTreat)
{
    std::swap(distance[0], distance[1]);
    std::swap(absolPos[0], absolPos[1]);
    std::swap(distance[1], distance[2]);
    std::swap(absolPos[1], absolPos[2]);
    --distanceToTreat;
}

//===================================================================
void treatLimitAngle(float &degreeAngleA, float &degreeAngleB)
{
    if(std::abs(degreeAngleA - degreeAngleB) > 90.0f)
    {
        if(degreeAngleB < degreeAngleA)
        {
            degreeAngleB += 360.0f;
        }
        else
        {
            degreeAngleA += 360.0f;
        }
    }
}

//===================================================================
std::optional<uint32_t> getLimitIndex(const bool pointIn[], const float distanceReal[], uint32_t i)
{
    if(i == 0 || i == 2)
    {
        return 1;
    }
    else
    {
        if(pointIn[0] && !pointIn[2])
        {
            return 0;
        }
        else if(!pointIn[0] && pointIn[2])
        {
            return 2;
        }
        else if(pointIn[0] && pointIn[2])
        {
            return (distanceReal[0] < distanceReal[2]) ? 0 : 2;
        }
        else
        {
            return {};
        }
    }
}

//===================================================================
float getQuarterAngle(float angle)
{
    if(angle < 89.0f)
    {
        return angle;
    }
    else if(angle < 269.0f)
    {
        return std::abs(angle - 180.0f);
    }
    else
    {
        return std::abs(angle - 360.0f);
    }
}

//===================================================================
void FirstPersonDisplaySystem::fillVertexFromEntity(uint32_t numEntity, uint32_t numIteration,
                                                    float distance)
{
    VerticesData &vertex = getClearedVertice(numIteration);

    OptUint_t numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::POSITION_VERTEX_COMPONENT);
    assert(numCom);
    PositionVertexComponent &posComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::SPRITE_TEXTURE_COMPONENT);
    assert(numCom);
    SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::GENERAL_COLLISION_COMPONENT);
    assert(numCom);
    GeneralCollisionComponent &collComp = m_componentsContainer.m_vectGeneralCollisionComp[*numCom];
    bool displayBehindWall = false;
    if(collComp.m_tagA == CollisionTag_e::ENEMY_CT)
    {
        numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::FPS_VISIBLE_STATIC_ELEMENT_COMPONENT);
        assert(numCom);
        FPSVisibleStaticElementComponent &fpsComp = m_componentsContainer.m_vectFPSVisibleStaticElementComp[*numCom];
        //if height sprite > 2 display even if behind wall
        if(fpsComp.m_inGameSpriteSize.second > 1.3f)
        {
            displayBehindWall = true;
        }
    }
    //if behind wall
    if(vertex.loadVertexStandardEntityByLine(posComp, spriteComp, distance,
                                             m_memRaycastDist, displayBehindWall) && displayBehindWall)
    {
        distance += 15.0f;
    }
    m_entitiesNumMem.insert(EntityData(distance, spriteComp.m_spriteData->m_textureNum, numIteration));
}

//===================================================================
VerticesData &FirstPersonDisplaySystem::getClearedVertice(uint32_t index)
{
    //use 1 vertex for 1 sprite for beginning
    if(index < m_vectWallDoorVerticesData.size())
    {
        m_vectWallDoorVerticesData[index].clear();
        m_vectWallDoorVerticesData[index].setShaderType(Shader_e::COLORED_TEXTURE_S);
    }
    else
    {
        do
        {
            m_vectWallDoorVerticesData.push_back(VerticesData(Shader_e::COLORED_TEXTURE_S));
        }
        while(index >= m_vectWallDoorVerticesData.size());
        assert(index < m_vectWallDoorVerticesData.size());
    }
    return m_vectWallDoorVerticesData[index];
}

//===================================================================
void FirstPersonDisplaySystem::setVectTextures(std::vector<Texture> &vectTexture)
{
    m_ptrVectTexture = &vectTexture;
    m_vectWallDoorVerticesData.reserve(50);
}

//===================================================================
bool FirstPersonDisplaySystem::confNormalEntityVertex(const std::pair<uint32_t, bool> &entityData,
                                                      CollisionTag_e tag, float lateralPosGL, float distance, float distanceBrut)
{
    uint32_t numEntity = entityData.first;
    OptUint_t numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::POSITION_VERTEX_COMPONENT);
    assert(numCom);
    PositionVertexComponent &positionComp = m_componentsContainer.m_vectPositionVertexComp[*numCom];
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::FPS_VISIBLE_STATIC_ELEMENT_COMPONENT);
    assert(numCom);
    FPSVisibleStaticElementComponent &fpsStaticComp = m_componentsContainer.m_vectFPSVisibleStaticElementComp[*numCom];
    //quickfix
    if(tag != CollisionTag_e::ENEMY_CT && distance < MIN_DISTANCE_RAYCAST)
    {
        distance = MIN_DISTANCE_RAYCAST;
    }
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::SPRITE_TEXTURE_COMPONENT);
    assert(numCom);
    SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
    spriteComp.m_reverseVisibilityRate = getFogIntensity(distanceBrut);
    positionComp.m_vertex.resize(4);
    //convert to GL context
    float distanceFactor = distance / LEVEL_TILE_SIZE_PX;
    float halfLateralSize = fpsStaticComp.m_inGameSpriteSize.first  / distanceFactor,
            downPos, upPos;
    if(tag == CollisionTag_e::BULLET_ENEMY_CT || tag == CollisionTag_e::BULLET_PLAYER_CT)
    {
        numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::SHOT_CONF_COMPONENT);
        assert(numCom);
        ShotConfComponent &shotComp = m_componentsContainer.m_vectShotConfComp[*numCom];
        if(!shotComp.m_destructPhase)
        {
            downPos = -0.3f / distanceFactor;
        }
        else
        {
            downPos = -(fpsStaticComp.m_inGameSpriteSize.second / distanceFactor) / 1.6f;
        }
        upPos = downPos + fpsStaticComp.m_inGameSpriteSize.second / distanceFactor;
    }
    else if((tag == CollisionTag_e::IMPACT_CT || tag == CollisionTag_e::GHOST_CT) &&
            fpsStaticComp.m_levelElementType == LevelStaticElementType_e::IMPACT)
    {
        numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::IMPACT_CONF_COMPONENT);
        assert(numCom);
        ImpactShotComponent &impactComp = m_componentsContainer.m_vectImpactShotComp[*numCom];
        downPos = (impactComp.m_currentVerticalPos + impactComp.m_moveUp) / distanceFactor;
        upPos = downPos + fpsStaticComp.m_inGameSpriteSize.second / distanceFactor;
    }
    else if(fpsStaticComp.m_levelElementType == LevelStaticElementType_e::CEILING)
    {
        upPos = RAYCAST_VERTICAL_SIZE / distanceFactor;
        downPos = upPos - fpsStaticComp.m_inGameSpriteSize.second / distanceFactor;
    }
    else
    {
        downPos = -RAYCAST_VERTICAL_SIZE / distanceFactor;
        upPos = downPos + fpsStaticComp.m_inGameSpriteSize.second / distanceFactor;
    }
    positionComp.m_vertex[0].first = lateralPosGL - halfLateralSize;
    positionComp.m_vertex[0].second = upPos;
    positionComp.m_vertex[1].first = lateralPosGL + halfLateralSize;
    positionComp.m_vertex[1].second = upPos;
    positionComp.m_vertex[2].first = lateralPosGL + halfLateralSize;
    positionComp.m_vertex[2].second = downPos;
    positionComp.m_vertex[3].first = lateralPosGL - halfLateralSize;
    positionComp.m_vertex[3].second = downPos;
    return true;
}

//===================================================================
void FirstPersonDisplaySystem::drawVertex()
{
    m_shader->use();
    drawTextureBackground();
    //DONT WORK for multiple player
    for(uint32_t i = 0; i < mVectNumEntity.size(); ++i)
    {
        uint32_t numIteration;
        for(std::multiset<EntityData>::const_iterator it = m_entitiesNumMem.begin(); it != m_entitiesNumMem.end(); ++it)
        {
            numIteration = it->m_iterationNum;
            if(m_vectWallDoorVerticesData[numIteration].getNumberOfIndex() == 0)
            {
                continue;
            }
            assert(numIteration < m_vectWallDoorVerticesData.size());
            m_ptrVectTexture->operator[](static_cast<uint32_t>(it->m_textureNum)).bind();
            m_vectWallDoorVerticesData[numIteration].confVertexBuffer();
            m_vectWallDoorVerticesData[numIteration].drawElement();
        }
    }
}

//===================================================================
void FirstPersonDisplaySystem::drawTextureBackground()
{
    OptUint_t numCom;
    if(m_groundSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundSimpleTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        setShader(*m_memShaders.second);
        m_ptrVectTexture->operator[](static_cast<uint32_t>(spriteComp.m_spriteData->m_textureNum)).bind();
        m_groundSimpleTextVertice.confVertexBuffer();
        m_groundSimpleTextVertice.drawElement();
    }
    if(m_ceilingSimpleTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingSimpleTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        setShader(*m_memShaders.second);
        m_ptrVectTexture->operator[](static_cast<uint32_t>(spriteComp.m_spriteData->m_textureNum)).bind();
        m_ceilingSimpleVertice.confVertexBuffer();
        m_ceilingSimpleVertice.drawElement();
    }
    setShader(*m_memShaders.first);
    if(m_groundTiledTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundTiledTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        m_ptrVectTexture->operator[](static_cast<uint32_t>(spriteComp.m_spriteData->m_textureNum)).bind();
        m_groundTiledTextVertice.confVertexBuffer();
        m_groundTiledTextVertice.drawElement();
    }
    if(m_ceilingTiledTextBackground)
    {
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingTiledTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        SpriteTextureComponent &spriteComp = m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        m_ptrVectTexture->operator[](static_cast<uint32_t>(spriteComp.m_spriteData->m_textureNum)).bind();
        m_ceilingTiledVertice.confVertexBuffer();
        m_ceilingTiledVertice.drawElement();
    }
    mptrSystemManager->searchSystemByType<ColorDisplaySystem>(
                static_cast<uint32_t>(Systems_e::COLOR_DISPLAY_SYSTEM))->drawBackgroundFog();
    setShader(*m_memShaders.first);
}

//===================================================================
void FirstPersonDisplaySystem::addShaders(Shader &shaderTextColor, Shader &shaderText)
{
    m_memShaders = {&shaderTextColor, &shaderText};
    setShader(*m_memShaders.first);
}

//===================================================================
void FirstPersonDisplaySystem::setShader(Shader &shader)
{
    m_shader = &shader;
    m_shader->use();
}

//===================================================================
void FirstPersonDisplaySystem::memGroundBackgroundEntity(uint32_t entity, bool simpleTexture)
{
    if(simpleTexture)
    {
        m_groundSimpleTextBackground = entity;
        m_groundCeilingSimpleTextureActive = true;
    }
    else
    {
        m_groundTiledTextBackground = entity;
        m_backgroundRaycastActive = true;
        m_groundTiledTextVertice.reserveVertex(RAYCAST_LINE_NUMBER *
                                               RAYCAST_GROUND_CEILING_NUMBER * 16);
        m_groundTiledTextVertice.reserveIndices(RAYCAST_LINE_NUMBER * RAYCAST_GROUND_CEILING_NUMBER * 6);
    }
}

//===================================================================
void FirstPersonDisplaySystem::memCeilingBackgroundEntity(uint32_t entity, bool simpleTexture)
{
    if(simpleTexture)
    {
        m_ceilingSimpleTextBackground = entity;
        m_groundCeilingSimpleTextureActive = true;
    }
    else
    {
        m_ceilingTiledTextBackground = entity;
        m_backgroundRaycastActive = true;
        m_ceilingTiledVertice.reserveVertex(RAYCAST_LINE_NUMBER *
                                            RAYCAST_GROUND_CEILING_NUMBER * 16);
        m_ceilingTiledVertice.reserveIndices(RAYCAST_LINE_NUMBER * RAYCAST_GROUND_CEILING_NUMBER * 6);
    }
}

//===================================================================
void FirstPersonDisplaySystem::clearBackgroundData()
{
    m_ceilingTiledTextBackground = std::nullopt;
    m_groundTiledTextBackground = std::nullopt;
    m_groundSimpleTextBackground = std::nullopt;
    m_ceilingSimpleTextBackground = std::nullopt;
    m_groundCeilingSimpleTextureActive = false;
    m_backgroundRaycastActive = false;
    m_ceilingTextureSize = {};
    m_groundTextureSize = {};
}

//===================================================================
bool FirstPersonDisplaySystem::rayCasting(uint32_t observerEntity)
{
    optionalTargetRaycast_t targetPoint;
    //WORK FOR ONE PLAYER ONLY
    if(m_groundTiledTextBackground)
    {
        m_groundTiledTextVertice.clear();
    }
    if(m_ceilingTiledTextBackground)
    {
        m_ceilingTiledVertice.clear();
    }
    OptUint_t numCom = m_newComponentManager.getComponentEmplacement(observerEntity, Components_e::MAP_COORD_COMPONENT);
    assert(numCom);
    MapCoordComponent &mapCompCamera = m_componentsContainer.m_vectMapCoordComp[*numCom];
    OptUint_t compNum = m_newComponentManager.getComponentEmplacement(m_playerEntity, Components_e::PLAYER_CONF_COMPONENT);
    assert(compNum);
    PlayerConfComponent &playerConfComp = m_componentsContainer.m_vectPlayerConfComp[*compNum];
    if(isInsideWall(mapCompCamera.m_absoluteMapPositionPX))
    {
        playerConfComp.m_insideWall = true;
        return true;
    }
    else
    {
        playerConfComp.m_insideWall = false;
    }
    numCom = m_newComponentManager.getComponentEmplacement(observerEntity, Components_e::MOVEABLE_COMPONENT);
    assert(numCom);
    MoveableComponent &moveComp = m_componentsContainer.m_vectMoveableComp[*numCom];
    // float leftAngle = moveComp.m_degreeOrientation + HALF_CONE_VISION;
    float radiantObserverAngle = getRadiantAngle(moveComp.m_degreeOrientation);
    float currentRadiantAngle, currentCosRadiant, currentSinRadiant, currentHalfTanRadiant, currentLateralScreen = -1.0f;
    float rayOffset, cameraX;
    float distanceBrut;

    ///GROK
    // dans rayCasting(), avant la boucle
    for(ColumnRayHit &h : m_columnHits)
    {
        h.m_valid = false;
    }
    m_raycastingGroups.clear();
    ///GROK

    //mem entity num & distances
    for(uint32_t j = 0; j < RAYCAST_LINE_NUMBER; ++j)
    {
        ////////////////////Correction Grok
        cameraX = 2.0f * j / (RAYCAST_LINE_NUMBER - 1.0f) - 1.0f;
        // === LA LIGNE QUI CORRIGE TOUT ===
        rayOffset = std::atan(cameraX * m_tanHalfFov);
        // Attention au signe (teste les deux si besoin)
        currentRadiantAngle = radiantObserverAngle - rayOffset;
        if(currentRadiantAngle < EPSILON_FLOAT)
        {
            currentRadiantAngle += PI_DOUBLE;
        }
        ////////////////////Correction Grok
        currentCosRadiant = std::cos(currentRadiantAngle);
        currentSinRadiant = std::sin(currentRadiantAngle);
        currentHalfTanRadiant = std::tan(std::fmod(currentRadiantAngle, PI_HALF));
        targetPoint = calcLineSegmentRaycast/*Optimized*/(mapCompCamera.m_absoluteMapPositionPX, true, {currentCosRadiant, currentSinRadiant}, currentHalfTanRadiant,
                                                      playerConfComp.m_crush);
        if(targetPoint)
        {
            m_memRaycastDist[j] = getCameraDistanceOptimized(mapCompCamera.m_absoluteMapPositionPX, targetPoint->m_position, m_currentPlayerDir.first, m_currentPlayerDir.second);
            distanceBrut = getDistance(mapCompCamera.m_absoluteMapPositionPX, (targetPoint->m_position));
            ///GROK
            // dans la boucle, quand targetPoint est valide :
            m_columnHits[j].m_valid = true;
            m_columnHits[j].m_entity = *targetPoint->m_numEntity;
            m_columnHits[j].m_intersect = {
                m_memRaycastDist[j],
                targetPoint->m_textPos,
                j,
                distanceBrut
            };
            ///GROK
        }
        else
        {
            m_memRaycastDist[j] = -1.0f;
        }
        if(m_backgroundRaycastActive)
        {
            calcVerticalBackgroundLineRaycast(mapCompCamera.m_absoluteMapPositionPX, currentRadiantAngle, {currentCosRadiant, currentSinRadiant}, currentLateralScreen,
                                              radiantObserverAngle);
        }
        currentLateralScreen += SCREEN_HORIZ_BACKGROUND_GL_STEP;
    }
    return false;
}

//===================================================================
void FirstPersonDisplaySystem::buildRaycastingGroups()
{
    m_raycastingGroups.clear();

    // entity -> index dans m_raycastingGroups
    // quelques dizaines de murs visibles : vector + recherche linéaire
    // suffit largement et reste sans heap imprévisible
    std::vector<uint32_t> entityToGroup;
    entityToGroup.reserve(64);
    m_raycastingGroups.reserve(64);

    auto findGroup = [&](uint32_t entity) -> int32_t
    {
        for(uint32_t i = 0; i < entityToGroup.size(); ++i)
        {
            if(entityToGroup[i] == entity)
            {
                return static_cast<int32_t>(i);
            }
        }
        return -1;
    };

    for(uint32_t j = 0; j < RAYCAST_LINE_NUMBER; ++j)
    {
        if(!m_columnHits[j].m_valid)
        {
            continue;
        }
        const uint32_t entity = m_columnHits[j].m_entity;
        int32_t group = findGroup(entity);
        if(group < 0)
        {
            entityToGroup.push_back(entity);
            m_raycastingGroups.push_back({entity, {}});
            m_raycastingGroups.back().second.reserve(32);
            group = static_cast<int32_t>(m_raycastingGroups.size() - 1);
        }
        m_raycastingGroups[group].second.push_back(m_columnHits[j].m_intersect);
    }
}

//===================================================================
bool FirstPersonDisplaySystem::isInsideWall(const PairFloat_t &pos)
{
    std::optional<ElementRaycast> element = Level::getElementCase({static_cast<uint32_t>(pos.first / LEVEL_TILE_SIZE_PX),
                                                                   static_cast<uint32_t>(pos.second / LEVEL_TILE_SIZE_PX)});
    if(element)
    {
        OptUint_t numCom;
        if(element->m_typeStd == LevelCaseType_e::WALL_LC)
        {
            numCom = m_newComponentManager.getComponentEmplacement(element->m_numEntity, Components_e::MAP_COORD_COMPONENT);
            assert(numCom);
            MapCoordComponent &mapComp = m_componentsContainer.m_vectMapCoordComp[*numCom];
            numCom = m_newComponentManager.getComponentEmplacement(element->m_numEntity, Components_e::RECTANGLE_COLLISION_COMPONENT);
            assert(numCom);
            RectangleCollisionComponent &rectComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
            if(checkPointRectCollision(pos, mapComp.m_absoluteMapPositionPX, rectComp.m_size))
            {
                return true;
            }
        }
        if(element->m_memMoveWall)
        {
            for(std::set<uint32_t>::const_iterator it = element->m_memMoveWall->begin(); it != element->m_memMoveWall->end(); ++it)
            {
                numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::MAP_COORD_COMPONENT);
                assert(numCom);
                MapCoordComponent &mapComp = m_componentsContainer.m_vectMapCoordComp[*numCom];

                numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::RECTANGLE_COLLISION_COMPONENT);
                assert(numCom);
                RectangleCollisionComponent &rectComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
                if(checkPointRectCollision(pos, mapComp.m_absoluteMapPositionPX, rectComp.m_size))
                {
                    return true;
                }
            }
        }
        if(element->m_memStaticMoveableWall)
        {
            for(std::set<uint32_t>::const_iterator it = element->m_memStaticMoveableWall->begin(); it != element->m_memStaticMoveableWall->end(); ++it)
            {
                numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::MAP_COORD_COMPONENT);
                assert(numCom);
                MapCoordComponent &mapComp = m_componentsContainer.m_vectMapCoordComp[*numCom];
                numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::RECTANGLE_COLLISION_COMPONENT);
                assert(numCom);
                RectangleCollisionComponent &rectComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
                if(checkPointRectCollision(pos, mapComp.m_absoluteMapPositionPX, rectComp.m_size))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

//===================================================================
void FirstPersonDisplaySystem::calcVerticalBackgroundLineRaycast(const PairFloat_t &observerPos, float currentRadiantAngle, const PairFloat_t &currentCosSinRadiant,
                                                                 float currentGLLatPos, float radiantObserverAngle)
{
    PairFloat_t currentGroundGLA = {currentGLLatPos, -1.0f},
            currentGroundGLB = {currentGLLatPos + SCREEN_HORIZ_BACKGROUND_GL_STEP,
                                -1.0f + SCREEN_VERT_BACKGROUND_GL_STEP},
            currentCeilingGLA = {currentGLLatPos, 1.0f},
            currentCeilingGLB = {currentGLLatPos + SCREEN_HORIZ_BACKGROUND_GL_STEP,
                                 1.0f - SCREEN_VERT_BACKGROUND_GL_STEP};
    PairFloat_t currentPoint, pairMod;
    OptUint_t numCom;
    SpriteTextureComponent *spriteGroundComp, *spriteCeilingComp;
    float totalDistanceTarget;
    bool ground = false, ceiling = false;
    float calcAngle = std::cos(std::abs(radiantObserverAngle - currentRadiantAngle));
    if(m_groundTiledTextBackground)
    {
        ground = true;
        numCom = m_newComponentManager.getComponentEmplacement(*m_groundTiledTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        spriteGroundComp = &m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        if(!m_groundTextureSize)
        {
            m_groundTextureSize = {spriteGroundComp->m_spriteData->m_texturePosVertex[1].first -
                                       spriteGroundComp->m_spriteData->m_texturePosVertex[0].first,
                                   spriteGroundComp->m_spriteData->m_texturePosVertex[3].second -
                                       spriteGroundComp->m_spriteData->m_texturePosVertex[0].second};
        }
    }
    if(m_ceilingTiledTextBackground)
    {
        ceiling = true;
        numCom = m_newComponentManager.getComponentEmplacement(*m_ceilingTiledTextBackground, Components_e::SPRITE_TEXTURE_COMPONENT);
        assert(numCom);
        spriteCeilingComp = &m_componentsContainer.m_vectSpriteTextureComp[*numCom];
        if(!m_ceilingTextureSize)
        {
            m_ceilingTextureSize = {spriteCeilingComp->m_spriteData->m_texturePosVertex[1].first -
                                    spriteCeilingComp->m_spriteData->m_texturePosVertex[0].first,
                                    spriteCeilingComp->m_spriteData->m_texturePosVertex[3].second -
                                    spriteCeilingComp->m_spriteData->m_texturePosVertex[0].second};
        }
    }
    if(!m_memBackgroundDistance)
    {
        m_memBackgroundDistance = std::array<float, RAYCAST_GROUND_CEILING_NUMBER>();
        for(uint32_t i = 0; i < RAYCAST_GROUND_CEILING_NUMBER; ++i, currentGroundGLA.second += SCREEN_VERT_BACKGROUND_GL_STEP)
        {
            totalDistanceTarget = RAYCAST_GROUND_CEILING_FACTOR / std::abs(currentGroundGLA.second);////GROK
            currentPoint = observerPos;
            moveElementFromAngle(totalDistanceTarget, currentCosSinRadiant, currentPoint, true);
            (*m_memBackgroundDistance)[i] = getCameraDistanceOptimized(observerPos, currentPoint, currentCosSinRadiant.first, -currentCosSinRadiant.second);
        }
        currentGroundGLA = {currentGLLatPos, -1.0f};
    }
    for(uint32_t i = 0; i < RAYCAST_GROUND_CEILING_NUMBER; ++i)
    {
        totalDistanceTarget = (*m_memBackgroundDistance)[i] / calcAngle;
        currentPoint = observerPos;
        moveElementFromAngle(totalDistanceTarget, currentCosSinRadiant, currentPoint, true);
        if(ground || ceiling)
        {
            pairMod = {std::abs(std::fmod(currentPoint.first, LEVEL_TILE_SIZE_PX)),
                       std::abs(std::fmod(currentPoint.second, LEVEL_TILE_SIZE_PX))};
        }
        if(ground)
        {
            m_groundTiledTextVertice.loadPointBackgroundRaycasting(spriteGroundComp, currentGroundGLA, currentGroundGLB,
                                                                   *m_groundTextureSize, pairMod);
            currentGroundGLA.second += SCREEN_VERT_BACKGROUND_GL_STEP;
            currentGroundGLB.second += SCREEN_VERT_BACKGROUND_GL_STEP;
        }
        if(ceiling)
        {
            m_ceilingTiledVertice.loadPointBackgroundRaycasting(spriteCeilingComp, currentCeilingGLA, currentCeilingGLB,
                                                                *m_ceilingTextureSize, pairMod);
            currentCeilingGLA.second -= SCREEN_VERT_BACKGROUND_GL_STEP;
            currentCeilingGLB.second -= SCREEN_VERT_BACKGROUND_GL_STEP;
        }
    }
}

//===================================================================
optionalTargetRaycast_t FirstPersonDisplaySystem::calcLineSegmentRaycast(const PairFloat_t &originPoint,
                                                                         bool visual, const PairFloat_t &currentCosSinRadiant, float halfTanRadiant, bool scratchMode)
{
    std::optional<ElementRaycast> element;
    float textPos;
    bool lateral;
    std::optional<PairUI_t> currentCoord;
    std::optional<float> lateralLeadCoef, verticalLeadCoef;
    verticalLeadCoef = getLeadCoef(halfTanRadiant, currentCosSinRadiant, false);
    lateralLeadCoef = getLeadCoef(halfTanRadiant, currentCosSinRadiant, true);
    PairFloat_t currentPoint = scratchMode ? getCorrectedPosition(originPoint, currentCosSinRadiant) : originPoint;
    optionalTargetRaycast_t result;
    lateral = raycastPointLateral(currentCosSinRadiant, halfTanRadiant, originPoint);
    currentCoord = getCorrectedCoord(currentPoint, lateral, currentCosSinRadiant);
    element = Level::getElementCase(*currentCoord);
    if(element && element->m_type == LevelCaseType_e::DOOR_LC)
    {
        result = calcDoorSegmentRaycast(currentCosSinRadiant, lateralLeadCoef,
                                        verticalLeadCoef, currentPoint, *element);
        if(result)
        {
            return result;
        }
    }
    else if(element && element->m_type == LevelCaseType_e::WALL_MOVE_LC)
    {
        assert(element->m_memMoveWall);
        result = calcMovingWallSegmentRaycast(currentCosSinRadiant, lateralLeadCoef, verticalLeadCoef, currentPoint, *element);
        if(result)
        {
            return result;
        }
    }
    for(uint32_t k = 0; k < RAYCAST_DEPTH; ++k)//limit distance
    {
        //OOOOK get lateral dirty
        currentPoint = getLimitPointRayCasting(currentPoint, currentCosSinRadiant,
                                               lateralLeadCoef, verticalLeadCoef, lateral);
        currentCoord = getCorrectedCoord(currentPoint, lateral, currentCosSinRadiant);
        if(!currentCoord)
        {
            break;
        }
        element = Level::getElementCase(*currentCoord);
        if(element)
        {
            if(element->m_type == LevelCaseType_e::WALL_LC)
            {
                textPos = getRaycastTexturePos(currentCosSinRadiant, lateral, currentPoint);
                return TargetRaycast{currentPoint, textPos, element->m_numEntity};
            }
            else if(element->m_type == LevelCaseType_e::DOOR_LC)
            {
                result = calcDoorSegmentRaycast(currentCosSinRadiant, lateralLeadCoef, verticalLeadCoef, currentPoint, *element);
                if(result)
                {
                    return result;
                }
            }
            else if(element->m_type == LevelCaseType_e::WALL_MOVE_LC)
            {
                assert(element->m_memMoveWall);
                result = calcMovingWallSegmentRaycast(currentCosSinRadiant, lateralLeadCoef,
                                                      verticalLeadCoef, currentPoint, *element);
                if(result)
                {
                    return result;
                }
            }
            if(visual && element->m_type == LevelCaseType_e::EMPTY_LC)
            {
                if(std::fmod(currentPoint.first, LEVEL_TILE_SIZE_PX) < 0.01f &&
                        std::fmod(currentPoint.second, LEVEL_TILE_SIZE_PX) < 0.01f)
                {
                    optionalTargetRaycast_t result =
                            getTextureLimitCase(currentCosSinRadiant, *lateralLeadCoef, *verticalLeadCoef, *currentCoord, currentPoint, lateral);
                    if(result)
                    {
                        return result;
                    }
                }
            }
        }
    }
    if(visual)
    {
        return {};
    }
    else
    {
        return TargetRaycast{currentPoint, EPSILON_FLOAT, {}};
    }
}

//===================================================================
optionalTargetRaycast_t FirstPersonDisplaySystem::calcLineSegmentRaycastOptimized(const PairFloat_t &originPoint, bool visual, const PairFloat_t &currentCosSinRadiant,
                                                                                  float halfTanRadiant, bool scratchMode)
{
    const std::optional<float> verticalLeadCoef = getLeadCoef(halfTanRadiant, currentCosSinRadiant, false),
    lateralLeadCoef = getLeadCoef(halfTanRadiant, currentCosSinRadiant, true);
    PairFloat_t origin = scratchMode ? getCorrectedPosition(originPoint, currentCosSinRadiant) : originPoint;

    const float invTile = 1.0f / LEVEL_TILE_SIZE_PX;
    const float rayDirX = currentCosSinRadiant.first;
    const float rayDirY = -currentCosSinRadiant.second; // +Y monde quand sin < 0

    float posX = origin.first  * invTile;
    float posY = origin.second * invTile;

    int32_t mapX = static_cast<int32_t>(posX);
    int32_t mapY = static_cast<int32_t>(posY);
    if(posX < 0.0f) mapX = -1;
    if(posY < 0.0f) mapY = -1;

    const float absDirX = std::abs(rayDirX);
    const float absDirY = std::abs(rayDirY);
    const float deltaDistX = (absDirX < 1e-8f) ? 1e30f : 1.0f / absDirX;
    const float deltaDistY = (absDirY < 1e-8f) ? 1e30f : 1.0f / absDirY;

    const int32_t stepX = (rayDirX < 0.0f) ? -1 : 1;
    const int32_t stepY = (rayDirY < 0.0f) ? -1 : 1;

    float sideDistX = (rayDirX < 0.0f)
                          ? (posX - static_cast<float>(mapX)) * deltaDistX
                          : (static_cast<float>(mapX) + 1.0f - posX) * deltaDistX;
    float sideDistY = (rayDirY < 0.0f)
                          ? (posY - static_cast<float>(mapY)) * deltaDistY
                          : (static_cast<float>(mapY) + 1.0f - posY) * deltaDistY;
    auto makeHitPoint = [&](float perpTiles) -> PairFloat_t
    {
        return {
            origin.first  + rayDirX * perpTiles * LEVEL_TILE_SIZE_PX,
            origin.second + rayDirY * perpTiles * LEVEL_TILE_SIZE_PX
        };
    };

    auto treatCell = [&](PairFloat_t currentPoint,
                         bool lateral,
                         const PairUI_t &coord) -> optionalTargetRaycast_t
    {
        std::optional<ElementRaycast> element = Level::getElementCase(coord);
        if(!element)
        {
            return std::nullopt;
        }

        if(element->m_type == LevelCaseType_e::WALL_LC)
        {
            const float textPos = getRaycastTexturePos(currentCosSinRadiant, lateral, currentPoint);
            return TargetRaycast{currentPoint, textPos, element->m_numEntity};
        }
        if(element->m_type == LevelCaseType_e::DOOR_LC)
        {
            optionalTargetRaycast_t result = calcDoorSegmentRaycast(currentCosSinRadiant, lateralLeadCoef, verticalLeadCoef, currentPoint, *element);
            if(result)
            {
                return result;
            }
        }
        else if(element->m_type == LevelCaseType_e::WALL_MOVE_LC)
        {
            assert(element->m_memMoveWall);
            optionalTargetRaycast_t result = calcMovingWallSegmentRaycast(currentCosSinRadiant, lateralLeadCoef, verticalLeadCoef, currentPoint, *element);
            if(result)
            {
                return result;
            }
        }
        return std::nullopt;
    };

    // Case de départ (même comportement qu'avant)
    if(mapX >= 0 && mapY >= 0)
    {
        const PairUI_t startCoord
            {
            static_cast<uint32_t>(mapX),
            static_cast<uint32_t>(mapY)
        };
        const bool startLateral = raycastPointLateral(currentCosSinRadiant, halfTanRadiant, originPoint);
        optionalTargetRaycast_t startHit = treatCell(origin, startLateral, startCoord);
        if(startHit)
        {
            return startHit;
        }
    }

    bool lateral = false;
    for(uint32_t k = 0; k < RAYCAST_DEPTH; ++k)
    {
        if(sideDistX < sideDistY)
        {
            sideDistX += deltaDistX;
            mapX += stepX;
            lateral = false; // face E/W
        }
        else
        {
            sideDistY += deltaDistY;
            mapY += stepY;
            lateral = true;  // face N/S
        }

        if(mapX < 0 || mapY < 0)
        {
            break;
        }

        const PairUI_t coord{
            static_cast<uint32_t>(mapX),
            static_cast<uint32_t>(mapY)
        };

        // Distance jusqu'au bord qu'on vient de franchir
        const float perpTiles = (lateral ? sideDistY - deltaDistY
                                         : sideDistX - deltaDistX) - 1e-4f;
        const PairFloat_t currentPoint = makeHitPoint(perpTiles);

        if(!Level::getElementCase(coord))
        {
            break;
        }

        optionalTargetRaycast_t hit = treatCell(currentPoint, lateral, coord);
        if(hit)
        {
            return hit;
        }
    }

    if(visual)
    {
        return {};
    }
    const float endTiles = (lateral ? sideDistY : sideDistX) - (lateral ? deltaDistY : deltaDistX);
    return TargetRaycast{makeHitPoint(endTiles), EPSILON_FLOAT, {}};
}

//===================================================================
float getRaycastTexturePos(const PairFloat_t &radiantCosSin, bool lateral, const PairFloat_t &pos)
{
    if(lateral)
    {
        if(radiantCosSin.second >= 0.0f)
        {
            return std::fmod(pos.first, LEVEL_TILE_SIZE_PX);
        }
        else
        {
            return std::abs(std::fmod(pos.first, LEVEL_TILE_SIZE_PX) - LEVEL_TILE_SIZE_PX);
        }
    }
    else
    {
        if(radiantCosSin.first >= 0.0f)
        {
            return std::fmod(pos.second, LEVEL_TILE_SIZE_PX);
        }
        else
        {
            return std::abs(std::fmod(pos.second, LEVEL_TILE_SIZE_PX) - LEVEL_TILE_SIZE_PX);
        }
    }
}

//===================================================================
optionalTargetRaycast_t FirstPersonDisplaySystem::getTextureLimitCase(const PairFloat_t &currentCosSinRadiant, float lateralLeadCoef, float verticalLeadCoef,
                                                                      const PairUI_t &currentCoord,
                                                                      const PairFloat_t &currentPoint, bool lateral)
{
    PairUI_t pointA, pointB;
    float textPos;
    std::optional<ElementRaycast> elementA, elementB;
    pointA = (lateralLeadCoef < EPSILON_FLOAT) ? PairUI_t{currentCoord.first + 1, currentCoord.second} :
                                                   PairUI_t{currentCoord.first - 1, currentCoord.second};
    pointB = (verticalLeadCoef < EPSILON_FLOAT) ? PairUI_t{currentCoord.first, currentCoord.second + 1} :
                                                   PairUI_t{currentCoord.first, currentCoord.second - 1};
    elementA = (lateralLeadCoef > EPSILON_FLOAT) ? Level::getElementCase(pointA) : Level::getElementCase(pointB);
    elementB = (verticalLeadCoef > EPSILON_FLOAT) ? Level::getElementCase(pointA) : Level::getElementCase(pointB);
    if((elementA && (elementA->m_type == LevelCaseType_e::WALL_LC ||
                     (elementA->m_type == LevelCaseType_e::WALL_MOVE_LC && elementA->m_moveableWallStopped))) &&
            (elementB && (elementB->m_type == LevelCaseType_e::WALL_LC ||
                          (elementB->m_type == LevelCaseType_e::WALL_MOVE_LC && elementB->m_moveableWallStopped))))
    {
        textPos = getRaycastTexturePos(currentCosSinRadiant, lateral, {currentPoint.first + 1.0f, currentPoint.second + 1.0f});
        return TargetRaycast{currentPoint, textPos, elementA->m_numEntity};
    }
    return {};
}

//===================================================================
optionalTargetRaycast_t FirstPersonDisplaySystem::calcMovingWallSegmentRaycast(const PairFloat_t &currentCosSinRadiant,
                                                                               std::optional<float> lateralLeadCoef,
                                                                               std::optional<float> verticalLeadCoef,
                                                                               PairFloat_t &currentPoint,
                                                                               const ElementRaycast &element)
{
    assert(element.m_memMoveWall);
    PairFloat_t memBase = currentPoint;
    float memDistance;
    //first raycast result second distance
    std::optional<std::pair<TargetRaycast, float>> resultMem;
    std::set<uint32_t>::const_iterator it = element.m_memMoveWall->begin();
    OptUint_t numCom;
    for(; it != element.m_memMoveWall->end(); ++it)
    {
        bool lateralColl, textPosWall = false;
        numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::RECTANGLE_COLLISION_COMPONENT);
        assert(numCom);
        RectangleCollisionComponent &rectComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
        numCom = m_newComponentManager.getComponentEmplacement(*it, Components_e::MAP_COORD_COMPONENT);
        assert(numCom);
        MapCoordComponent &mapComp = m_componentsContainer.m_vectMapCoordComp[*numCom];
        //first case x pos limit second y pos limit
        PairFloat_t wallPos[2] = {{mapComp.m_absoluteMapPositionPX.first,
                                   mapComp.m_absoluteMapPositionPX.first +
                                   rectComp.m_size.first},
                                  {mapComp.m_absoluteMapPositionPX.second,
                                   mapComp.m_absoluteMapPositionPX.second +
                                   rectComp.m_size.second}};
        //exclude case
        if((currentCosSinRadiant.first < 0.0f && currentPoint.first < wallPos[0].first) ||
                (currentCosSinRadiant.first > 0.0f && currentPoint.first > wallPos[0].second))
        {
            textPosWall = false;
        }
        else if((currentCosSinRadiant.second > 0.0f && currentPoint.second < wallPos[1].first) ||
                (currentCosSinRadiant.second < 0.0f && currentPoint.second > wallPos[1].second))
        {
            textPosWall = false;
        }
        else if(lateralLeadCoef && treatLateralIntersectRect(currentPoint, wallPos, *lateralLeadCoef, currentCosSinRadiant.first))
        {
            lateralColl = true;
            textPosWall = true;
        }
        else if(verticalLeadCoef && treatVerticalIntersectRect(currentPoint, wallPos, *verticalLeadCoef, currentCosSinRadiant.second))
        {
            lateralColl = false;
            textPosWall = true;
        }
        if(textPosWall)
        {
            float textPosWall = getRaycastTexturePos(currentCosSinRadiant, lateralColl,
            {std::abs(wallPos[0].first - currentPoint.first),
             std::abs(wallPos[1].first - currentPoint.second)});
            if(element.m_memMoveWall->size() > 1)
            {
                memDistance = getDistance(currentPoint, memBase);
                if(!resultMem || memDistance < resultMem->second)
                {
                    resultMem = {{currentPoint, textPosWall, *it}, memDistance};
                }
            }
            else
            {
                return TargetRaycast{currentPoint, textPosWall, *it};
            }
        }
        currentPoint = memBase;
    }
    if(resultMem)
    {
        return resultMem->first;
    }
    return {};
}

//===================================================================
optionalTargetRaycast_t FirstPersonDisplaySystem::calcDoorSegmentRaycast(const PairFloat_t &radiantCosSin,
                                                                         std::optional<float> lateralLeadCoef,
                                                                         std::optional<float> verticalLeadCoef,
                                                                         PairFloat_t &currentPoint,
                                                                         const ElementRaycast &element)
{
    bool textFace, textLateral;
    std::optional<float> textPosDoor = treatDoorRaycast(element.m_numEntity, radiantCosSin,
                                                        currentPoint, lateralLeadCoef,
                                                        verticalLeadCoef, textLateral,
                                                        textFace);
    if(textPosDoor)
    {
        if(!textFace)
        {
            textPosDoor = 3.0f;
        }
        else
        {
            textPosDoor = getDoorRaycastTexturePos(*textPosDoor, radiantCosSin, textLateral, currentPoint);
        }
        return TargetRaycast{currentPoint, *textPosDoor, element.m_numEntity};
    }
    return {};
}

//===================================================================
std::optional<float> FirstPersonDisplaySystem::treatDoorRaycast(uint32_t numEntity, const PairFloat_t &currentCosSinRadiant,
                                                                PairFloat_t &currentPoint,
                                                                std::optional<float> lateralLeadCoef,
                                                                std::optional<float> verticalLeadCoef,
                                                                bool &textLateral, bool &textFace)
{
    bool ok;
    OptUint_t numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::DOOR_COMPONENT);
    assert(numCom);
    DoorComponent &doorComp = m_componentsContainer.m_vectDoorComp[*numCom];
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::RECTANGLE_COLLISION_COMPONENT);
    assert(numCom);
    RectangleCollisionComponent &rectComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
    numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::MAP_COORD_COMPONENT);
    assert(numCom);
    MapCoordComponent &mapComp = m_componentsContainer.m_vectMapCoordComp[*numCom];
    //first case x pos limit second y pos limit
    PairFloat_t doorPos[2] = {{mapComp.m_absoluteMapPositionPX.first,
                               mapComp.m_absoluteMapPositionPX.first +
                               rectComp.m_size.first},
                              {mapComp.m_absoluteMapPositionPX.second,
                               mapComp.m_absoluteMapPositionPX.second +
                               rectComp.m_size.second}};
    ok = treatDisplayDoor(currentCosSinRadiant, doorComp.m_vertical,currentPoint,
                          doorPos, verticalLeadCoef, lateralLeadCoef,
                          textLateral, textFace);
    if(ok)
    {
        //return diff display in case of door move
        if(!textFace || doorComp.m_currentState == DoorState_e::STATIC_CLOSED)
        {
            return 0.0f;
        }
        if(textLateral)
        {
            return LEVEL_TILE_SIZE_PX - rectComp.m_size.first;
        }
        else
        {
            return LEVEL_TILE_SIZE_PX - rectComp.m_size.second;
        }
    }
    return {};
}

//===================================================================
bool treatDisplayDoor(const PairFloat_t &currentCosSinRadiant, bool doorVertical, PairFloat_t &currentPoint,
                      const PairFloat_t doorPos[], std::optional<float> verticalLeadCoef,
                      std::optional<float> lateralLeadCoef, bool &textLateral, bool &textFace,
                      bool bull)
{
    //exclude case
    if((!bull && currentCosSinRadiant.first < 0.0f && currentPoint.first < doorPos[0].first) ||
            (currentCosSinRadiant.first > 0.0f && currentPoint.first > doorPos[0].second))
    {
        return false;
    }
    if((currentCosSinRadiant.second > 0.0f && currentPoint.second < doorPos[1].first) ||
            (currentCosSinRadiant.second < 0.0f && currentPoint.second > doorPos[1].second))
    {
        return false;
    }
    if(doorVertical)
    {
        if(lateralLeadCoef && treatLateralIntersectRect(currentPoint, doorPos, *lateralLeadCoef, currentCosSinRadiant.first))
        {
            //determine if this is face of the door
            textFace = false;
            return true;
        }
        if(verticalLeadCoef && treatVerticalIntersectRect(currentPoint, doorPos, *verticalLeadCoef, currentCosSinRadiant.second))
        {
            textLateral = false;
            textFace = true;
            return true;
        }
    }
    else
    {
        if(verticalLeadCoef && treatVerticalIntersectRect(currentPoint, doorPos, *verticalLeadCoef, currentCosSinRadiant.second))
        {
            textFace = false;
            return true;
        }
        if(lateralLeadCoef && treatLateralIntersectRect(currentPoint, doorPos, *lateralLeadCoef, currentCosSinRadiant.first))
        {
            textLateral = true;
            textFace = true;
            return true;
        }
    }
    return false;
}

//===================================================================
bool treatLateralIntersectRect(PairFloat_t &currentPoint, const PairFloat_t rectPos[],
                               float lateralLeadCoef, float radiantCosAngle)
{
    bool upCase;
    if(currentPoint.second <= rectPos[1].first)
    {
        upCase = true;
    }
    else if(currentPoint.second >= rectPos[1].second)
    {
        upCase = false;
    }
    else
    {
        return false;
    }
    float diffLat;
    PairFloat_t tmpPos = currentPoint;
    tmpPos.second = (upCase) ? rectPos[1].first : rectPos[1].second;
    if(std::abs(radiantCosAngle) > 0.0001f)
    {
        diffLat = lateralLeadCoef * std::abs(tmpPos.second - currentPoint.second) /
                LEVEL_TILE_SIZE_PX;
        tmpPos.first += diffLat;
    }
    if(tmpPos.first >= rectPos[0].first && tmpPos.first <= rectPos[0].second)
    {
        currentPoint = tmpPos;
        return true;
    }
    return false;
}

//===================================================================
bool treatVerticalIntersectRect(PairFloat_t &currentPoint, const PairFloat_t rectPos[],
                                float verticalLeadCoef, float radiantSinAngle)
{
    bool leftCase;
    if(currentPoint.first <= rectPos[0].first)
    {
        leftCase = true;
    }
    else if(currentPoint.first >= rectPos[0].second)
    {
        leftCase = false;
    }
    else
    {
        return false;
    }
    float diffVert;
    PairFloat_t tmpPos = currentPoint;
    tmpPos.first = (leftCase) ? rectPos[0].first : rectPos[0].second;
    if(std::abs(radiantSinAngle) > 0.001f)
    {
        diffVert = verticalLeadCoef * std::abs(tmpPos.first - currentPoint.first) /
                LEVEL_TILE_SIZE_PX;
        tmpPos.second += diffVert;
    }
    if(tmpPos.second >= rectPos[1].first && tmpPos.second <= rectPos[1].second)
    {
        currentPoint = tmpPos;
        return true;
    }
    return false;
}

//===================================================================
std::optional<PairUI_t> getCorrectedCoord(const PairFloat_t &currentPoint,
                                          bool lateral, const PairFloat_t radiantCosSinAngle)
{
    PairFloat_t point = currentPoint;
    bool fmodX = (std::fmod(point.first, LEVEL_TILE_SIZE_PX) <= 0.01f),
            fmodY = (std::fmod(point.second, LEVEL_TILE_SIZE_PX) <= 0.01f);
    //treat limit angle cube case
    //raycast on angle case
    if(fmodX && fmodY)
    {
        bool treat = false;
        std::optional<ElementRaycast> elementA, elementB;
        if(radiantCosSinAngle.first < EPSILON_FLOAT)
        {
            //NORTH WEST
            if(radiantCosSinAngle.second > EPSILON_FLOAT)
            {
                elementA = Level::getElementCase(*getLevelCoord({point.first - 1, point.second}));
                elementB = Level::getElementCase(*getLevelCoord({point.first, point.second - 1}));
                if(elementA && elementB && elementA->m_type == LevelCaseType_e::WALL_LC &&
                        elementB->m_type == LevelCaseType_e::WALL_LC)
                {
                    --point.first;
                    treat = true;
                }
            }
            //SOUTH WEST
            else
            {
                elementA = Level::getElementCase(*getLevelCoord(point));
                elementB = Level::getElementCase(*getLevelCoord({point.first - 1, point.second - 1}));
                if(elementA && elementB && elementA->m_type == LevelCaseType_e::WALL_LC &&
                        elementB->m_type == LevelCaseType_e::WALL_LC)
                {
                    treat = true;
                }
            }
        }
        else
        {
            //NORTH EAST
            if(radiantCosSinAngle.second > EPSILON_FLOAT)
            {
                elementA = Level::getElementCase(*getLevelCoord(point));
                elementB = Level::getElementCase(*getLevelCoord({point.first - 1, point.second - 1}));
                if(elementA && elementB && elementA->m_type == LevelCaseType_e::WALL_LC &&
                        elementB->m_type == LevelCaseType_e::WALL_LC)
                {
                    --point.second;
                    --point.first;
                    treat = true;
                }
            }
            //SOUTH EAST
            else
            {
                elementA = Level::getElementCase(*getLevelCoord({point.first - 1, point.second}));
                elementB = Level::getElementCase(*getLevelCoord({point.first, point.second - 1}));
                if(elementA && elementB && elementA->m_type == LevelCaseType_e::WALL_LC &&
                        elementB->m_type == LevelCaseType_e::WALL_LC)
                {
                    --point.first;
                    treat = true;
                }
            }
        }
        if(!treat)
        {
            if(radiantCosSinAngle.first < EPSILON_FLOAT)
            {
                --point.first;
            }
            if(radiantCosSinAngle.second > EPSILON_FLOAT)
            {
                --point.second;
            }
        }

    }
    else if(fmodY && radiantCosSinAngle.second > EPSILON_FLOAT &&
            (lateral || std::abs(radiantCosSinAngle.first) < 0.0001f))
    {
        --point.second;
    }
    else if(fmodX && !lateral && radiantCosSinAngle.first < EPSILON_FLOAT)
    {
        --point.first;
    }
    return getLevelCoord(point);
}

//===================================================================
std::optional<float> getModulo(float sinCosAngle, float position, float modulo, bool lateral)
{
    float result = std::fmod(position, modulo);
    if(result <= EPSILON_FLOAT)
    {
        //first cos second sin
        if((lateral && sinCosAngle < 0.0f) || (!lateral && sinCosAngle > 0.0f))
        {
            return {};
        }
    }
    return result;
}

//===================================================================
bool raycastPointLateral(const PairFloat_t &currentCosSinRadiant, float currentTanRadiant, const PairFloat_t &cameraPoint)
{
    bool lateral;
    if(!getLeadCoef(currentTanRadiant, currentCosSinRadiant, false))
    {
        lateral = true;
    }
    else if(!getLeadCoef(currentTanRadiant, currentCosSinRadiant, true))
    {
        lateral = false;
    }
    else
    {
        lateral = (static_cast<int32_t>(std::fmod(cameraPoint.first, LEVEL_TILE_SIZE_PX)) != 0);
    }
    return lateral;
}

//===================================================================
PairFloat_t getLimitPointRayCasting(const PairFloat_t &cameraPoint, const PairFloat_t &radiantCosSinAngle,
                                    std::optional<float> lateralLeadCoef,
                                    std::optional<float> verticalLeadCoef, bool &lateral)
{
    std::optional<float> modulo;
    PairFloat_t prevLimitPoint = cameraPoint;
    int32_t coordX;
    if(radiantCosSinAngle.first < 0.0f)
    {
        coordX = getCoord(prevLimitPoint.first, LEVEL_TILE_SIZE_PX);
    }
    else
    {
        coordX = static_cast<int32_t>(prevLimitPoint.first / LEVEL_TILE_SIZE_PX);
    }
    //limit case
    if(!verticalLeadCoef)
    {
        lateral = true;
        modulo = getModulo(radiantCosSinAngle.second, cameraPoint.second, LEVEL_TILE_SIZE_PX, false);
        if(!modulo)
        {
            modulo = LEVEL_TILE_SIZE_PX;
        }
        //down
        if(radiantCosSinAngle.second < 0.0f)
        {
            return {cameraPoint.first, cameraPoint.second + (LEVEL_TILE_SIZE_PX - *modulo)};
        }
        //up
        else
        {
            return {cameraPoint.first, cameraPoint.second - *modulo};
        }
    }
    //second limit case
    else if(!lateralLeadCoef)
    {
        lateral = false;
        modulo = getModulo(radiantCosSinAngle.first, cameraPoint.first, LEVEL_TILE_SIZE_PX, true);
        if(!modulo)
        {
            modulo = LEVEL_TILE_SIZE_PX;
        }
        //left
        if(radiantCosSinAngle.first < 0.0f)
        {
            return {cameraPoint.first - *modulo, cameraPoint.second};
        }
        //right
        else
        {
            return {cameraPoint.first + (LEVEL_TILE_SIZE_PX - *modulo), cameraPoint.second};
        }
    }
    float diffVert, diffLat;
    //check if lateral diff is out of case=================================
    modulo = getModulo(radiantCosSinAngle.second, cameraPoint.second, LEVEL_TILE_SIZE_PX, false);
    if(!modulo)
    {
        diffVert = LEVEL_TILE_SIZE_PX;
        if(radiantCosSinAngle.second > 0.0f)
        {
            diffVert = -diffVert;
        }
    }
    else
    {
        diffVert = (radiantCosSinAngle.second < 0.0f) ? LEVEL_TILE_SIZE_PX - *modulo : -(*modulo);
    }
    diffLat = *lateralLeadCoef * std::abs(diffVert) / LEVEL_TILE_SIZE_PX;
    //if lateral diff is in the same case
    prevLimitPoint.first += diffLat;
    if(static_cast<int32_t>(prevLimitPoint.first / LEVEL_TILE_SIZE_PX) == coordX)
    {
        prevLimitPoint.second += diffVert;
        lateral = true;
        return prevLimitPoint;
    }
    prevLimitPoint = cameraPoint;
    //check if vertical diff is out of case=================================
    modulo = getModulo(radiantCosSinAngle.first, cameraPoint.first, LEVEL_TILE_SIZE_PX, true);
    if(!modulo)
    {
        diffLat = (radiantCosSinAngle.first < 0.0f) ? -LEVEL_TILE_SIZE_PX : LEVEL_TILE_SIZE_PX;
    }
    else
    {
        diffLat = (radiantCosSinAngle.first < 0.0f) ? -(*modulo) : (LEVEL_TILE_SIZE_PX - *modulo);
    }
    diffVert = *verticalLeadCoef * std::abs(diffLat) / LEVEL_TILE_SIZE_PX;
    prevLimitPoint.first += diffLat;
    prevLimitPoint.second += diffVert;
    lateral = false;
    return prevLimitPoint;
}

//===================================================================
int32_t getCoord(float value, float tileSize)
{
    uint32_t coord = static_cast<uint32_t>(value / tileSize);
    if(std::fmod(value, tileSize) < 0.01f)
    {
        --coord;
    }
    return coord;
}

//===================================================================
std::optional<float> getLeadCoef(float halfTanRadiant, const PairFloat_t &currentCosSinRadiant, bool lateral)
{
    float tanRadiantAngleQuarter = halfTanRadiant, result;
    if((lateral && std::abs(currentCosSinRadiant.second) < 0.0001f) || (!lateral && std::abs(currentCosSinRadiant.first) < 0.0001f))
    {
        return {};
    }
    bool sinusPos = (currentCosSinRadiant.second > 0.0f),
    cosinusPos = (currentCosSinRadiant.first > 0.0f);
    if((lateral && sinusPos == cosinusPos) || (!lateral && cosinusPos != sinusPos))
    {
        result = LEVEL_TILE_SIZE_PX / tanRadiantAngleQuarter;
    }
    else
    {
        result = tanRadiantAngleQuarter * LEVEL_TILE_SIZE_PX;
    }
    if((lateral && currentCosSinRadiant.first < 0.0f) || (!lateral && currentCosSinRadiant.second > 0.0f))
    {
        result *= -1.0f;
    }
    return result;
}

//===================================================================
PairFloat_t FirstPersonDisplaySystem::getCenterPosition(const MapCoordComponent &mapComp,
                                                        GeneralCollisionComponent &genCollComp, float numEntity)
{
    switch (genCollComp.m_shape)
    {
    case CollisionShape_e::CIRCLE_C:
    case CollisionShape_e::SEGMENT_C://TMP
        break;
    case CollisionShape_e::RECTANGLE_C:
        OptUint_t numCom = m_newComponentManager.getComponentEmplacement(numEntity, Components_e::RECTANGLE_COLLISION_COMPONENT);
        assert(numCom);
        RectangleCollisionComponent &rectCollComp = m_componentsContainer.m_vectRectangleCollisionComp[*numCom];
        return {mapComp.m_absoluteMapPositionPX.first + rectCollComp.m_size.first / 2,
                    mapComp.m_absoluteMapPositionPX.second + rectCollComp.m_size.second / 2};
    }
    return mapComp.m_absoluteMapPositionPX;
}

//===================================================================
PairFloat_t getCorrectedPosition(const PairFloat_t &initPos, const PairFloat_t &currentCosSinradiant)
{
    PairFloat_t finalPos = initPos;
    if(std::abs(currentCosSinradiant.first) > 0.1f && static_cast<uint32_t>(std::fmod(initPos.first, LEVEL_TILE_SIZE_PX)) == 0)
    {
        if(currentCosSinradiant.first > EPSILON_FLOAT)
        {
            --finalPos.first;
        }
        else
        {
            ++finalPos.first;
        }
    }
    if(std::abs(currentCosSinradiant.second) > 0.1f && static_cast<uint32_t>(std::fmod(initPos.second, LEVEL_TILE_SIZE_PX)) == 0)
    {
        if(currentCosSinradiant.second < EPSILON_FLOAT)
        {
            --finalPos.second;
        }
        else
        {
            ++finalPos.second;
        }
    }
    return finalPos;
}

//===================================================================
float getDoorRaycastTexturePos(float textDoor, const PairFloat_t &radiantCosSin, bool lateral, const PairFloat_t &pos)
{
    float textPos = getRaycastTexturePos(radiantCosSin, lateral, pos);
    if((lateral && radiantCosSin.second >= 0.0f) ||
            (!lateral && radiantCosSin.first >= 0.0f))
    {
        return textPos + textDoor;
    }
    else
    {
        return textPos - textDoor;
    }
}

//===================================================================
float randFloat(float min, float max)
{
    float mmin = std::min(min, max), mmax = std::max(min, max);
    float diff = mmax - mmin;
    return mmin + std::fmod(std::rand(), diff);
}

//===================================================================
float getFogIntensity(float distance)
{
    if(distance < MIN_DISTANCE_FOG)
    {
        return 1.0f;
    }
    else
    {
        float distFog = distance - MIN_DISTANCE_FOG;
        if(distFog >= TOTAL_DISTANCE_FOG)
        {
            return 0.0f;
        }
        return std::abs((distFog / TOTAL_DISTANCE_FOG) - 1.0f);
    }
}
