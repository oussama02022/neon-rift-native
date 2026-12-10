# SYSTEMS_AUDIT — original JS vs native port (first-level mechanical scan)

**Status: first pass only. This is NOT the owner's requested file-by-file review.** The file-by-file review (reading each original file next to its port counterpart) was
attempted with parallel agents but stopped twice on the API usage limit; it must be re-run after the limit resets.

## Method (and its limits)
`audit.py` extracts every identifier (function / const / quoted key >= 6 chars) from each original `js/**/*.js` file (i18n tables skipped) and checks whether the same name
(case-insensitive, `_` ignored) appears anywhere in `app/src/main` (C++ / Kotlin / XML). The percentage is therefore a *hint*, not a verdict:
- A **low %** is expected for files that are DOM / canvas / PIXI / browser plumbing (engine.js, pixi.min.js, sdk.js, device.js, admob.js, iap.js, security.js, orientation.js,
  perf.js, autoQuality.js, quality.js, preloadTextures.js, main.js): the native app replaces them with GL, Android APIs or Kotlin views, with different names.
- A **low %** also appears for files ported under different names (renderers: bossArt/bossRealistic/enemyHD/enemyVisuals/realismFX/lifeFX/vfx/worldFX/scenery are drawn by `Renderer.cpp`).
- A **high %** does not prove the behaviour is identical; it only shows the names exist.

## Owner-changed / owner-removed on purpose (not gaps)
HUD customizer + layout mode (hudCustomizer / hudLayoutMode), vibration, music styles other than classic (music.js MUSIC_STYLE / RHYTHMS), auto-quality (owner 40), flow streak
lines, rings/auras around enemies, background speed lines, void rift + spectral charm as bullet procs (skinAbilities), OLED black theme, guards weaker than the boss, shop weapon
images, orb merge caps.

## Files worth a real read in the next pass (lowest coverage that are gameplay/UI, not plumbing)
- ui/menu.js, ui/companionsUI.js, ui/shop.js, ui/relicsUI.js, ui/stats.js, ui/settings.js (graphics resolution slider keys `_gfx*`), ui/languageSelect.js, ui/storyResult.js,
  ui/storyLoadout.js, ui/weaponSelect.js, ui/gameover.js, ui/levelup.js, ui/achievementsUI.js, ui/daily.js, ui/dailyChallengeUI.js, ui/exitGame.js (exit/back handling)
- systems/save.js (storage keys / migration / SAVE_MAX_CHARS), systems/playGames.js (cloud snapshot merge), systems/dash.js, systems/weaponProcs.js, systems/relics.js,
  systems/evolutions.js, systems/skinAbilities.js, systems/companionSkills.js
- entities/bullet.js (per-weapon textures + SEC_WEAPON_BOSS_MUL), entities/boss.js, entities/player.js (PISTOL_RANGE, canFire), entities/tankCannon.js, modes/story.js, modes/endless.js

## Raw scan (sorted from lowest to highest name coverage; "missing" lists up to 8 names)
```
12% core/autoQuality.js (1/8) missing: PART_K, RES_CAP, applyParticles, applyRes, paintState, setInterval, setTier
 13% core/quality.js (2/15) missing: GFX_COLOR_BOOST, GFX_RES_KEY, _gfxCtxFilterOK, _gfxTexResCache, gfxAntialias, gfxApply, gfxBoostCanvas, gfxFixShadow
 14% entities/bossRealistic.js (1/7) missing: bigEye, gearPath, metalPoly, ringBand, spokesSeam, turret
 16% entities/bossArt.js (1/6) missing: arcBand, evenodd, glowRing, ringLine, tracePath
 16% entities/orb.js (2/12) missing: ORB_MERGE_INTERVAL, ORB_MERGE_MIN_COUNT, ORB_MERGE_RADIUS_SQ, _getOrbKindTexture, _getOrbTexture, orb_kind_, orbsDraw, orbsMerge
 16% systems/worldFX.js (5/30) missing: bioTex, circuitTex, cityTex, ensureCont, glowOfScene, hslCss, hslRgb, kindOfScene
 18% core/sdk.js (2/11) missing: _sdkAvailable, _sdkEnvironment, sdkGameplayStart, sdkGameplayStop, sdkHappytime, sdkHideBanner, sdkInit, sdkLoadingStop
 21% core/engine.js (17/79) missing: GRAPHICS_SIZES, LAYER_SIZES, _ATLAS_MAX_ITEM, _ATLAS_PAD, _RING_LN, _atlasAlloc, _atlasCur, _atlasEnabled
 21% lib/pixi.min.js (4/19) missing: fragmentColor, gl_FragColor, median, texcoords, vColor, vFilterCoord, vFragCoord, vMaskCoord
 21% ui/menu.js (19/87) missing: BADGES_INTERVAL, MENU_FRAME_INTERVAL, MENU_PARTICLE_COUNT, _getMenuParticleSprite, _menuBadgesInterval, _menuCanvas, _stopGameCompletely, achBtn
 22% ui/companionsUI.js (7/31) missing: _compUIChips, abilityDesc, btnClass, btnDisabled, btnText, cardClass, compId, comp_equip
 24% ui/hudCustomizer.js (12/50) missing: HUD_ITEMS, HUD_LAYOUT_KEY, _hudBlockClick, _hudBuildEditor, _hudClamp, _hudDefaultLayout, _hudEdit, _hudEditDefault
 25% systems/juice.js (1/4) missing: ensureLayer, flashEl, tickTexts
 25% systems/realismFX.js (4/16) missing: angDiff, beginFrame, enemyExtras, flameTex, glowBudget, glowSprite, glowTex, neon_realism
 26% main.js (53/198) missing: AppPlugin, BACK_TIMEOUT, MUSIC_CHECK_INTERVAL, PLAYER_VISUAL_SCALE, _AURA_CFG, _BACK_CLOSE_BUTTONS, _BACK_PANELS_NO_CLOSE, _BACK_PANEL_ORDER
 26% systems/save.js (18/69) missing: ACH_KEY, CONTROLS_KEY, DAILY_KEY, RELICS_KEY, RUNSHARDS_KEY, SAVE_MAX_CHARS, SKINS_KEY, _resumeCache
 28% core/perf.js (2/7) missing: applyQualityLevel, gfxApply, perfDetectDevice, perfInit, perfInitVisibility
 28% core/preloadTextures.js (7/25) missing: _pcExtra, _pcSet, bulletColors, bulletRadii, elite_icon, enginePrewarmRing, failCount, guard_dot
 28% ui/exitGame.js (4/14) missing: AppPlugin, doExit, exit_back, exit_farewell, hideConfirm, i18nOnRerender, isNative, onDocClick
 29% core/controls.js (16/55) missing: BACK_IDS, CLICKABLE_SEL, DIR_BY_CODE, NAV_SEL, actNuke, actPause, actSettings, actStats
 29% ui/hud.js (18/61) missing: _HUD_ELS_TTL, _hudCache, _hudGetEls, _hudMeasureTop, _lastNukeFire, _lastSwitch, actives, chargePct
 30% core/state.js (26/85) missing: STORY_STORAGE_KEY, STORY_STORAGE_KEY_V1, STORY_STORAGE_KEY_V1_PLAYER, UUID_STORAGE_KEY, _cleanStars, _migrateStoryV1ToV2, autoPauseEl, gameCleanStuckState
 31% core/device.js (6/19) missing: GAME_KEYS, _kindT, coarsePtr, detectKind, finePtr, gamepadconnected, gamepaddisconnected, keydown
 32% core/utils.js (10/31) missing: _STORE_BAK, _STORE_CORRUPT, _bossAlertTimeout, _getParticleTexture, _particlePool, _storeFreeSpace, _storeIntact, _storeLastWarn
 33% systems/lifeFX.js (8/24) missing: angDiff, beginFrame, cachedTex, compAlt, compEmit, compPost, drawParts, glowLeft
 34% core/admob.js (15/44) missing: _adLog, _adShown, _adStartTime, _admobMenuVisible, _admobPlugin, _admobReady, _admobRequestConsent, _bannerPreloaded
 34% systems/music.js (26/75) missing: BASS_TIMBRE, CHORD_T, MAX_BIG, MUSIC_DIR, MUSIC_STYLE_KEY, MusicManager, RHYTHMS, _disableOldMusicSystem
 34% ui/shop.js (46/132) missing: Listeners, SHOP_TABS, SHOP_WEAPON_MAX, _shopActivateTab, _shopAfterRender, _shopCanBuy, _shopCompChips, _shopCurrentTab
 35% core/input.js (18/51) missing: DEAD_ZONE, INPUT_CONSTANTS, MAX_DIST, _dynJoy, _isUIElement, _joyGeom, _joyWas, ctrlEl
 35% systems/playGames.js (28/79) missing: PLAY_GAMES_ENABLED, _backupLocalBeforeApply, _inputInvalidateBCCache, _markAchSynced, _mergeSnapshot, _readAchSynced, _readButtonCustomization, _sanitizeCloudSnapshot
 37% ui/hudLayoutMode.js (3/8) missing: POS_NAMES, SIZE_NAMES, buildSection, renderSection, syncUI
 37% ui/relicsUI.js (15/40) missing: btnClass, btnText, canAfford, container, evoTxt, i18nOnRerender, infoLines, isEquipped
 37% ui/stats.js (12/32) missing: _statsBuildEvolutionsHTML, _statsInstallCloseWatcher, _statsPanelObserver, activeId, critDmgPct, dmgPct, evo_active, evo_sub
 40% systems/vfx.js (11/27) missing: biomeTint, buildUI, edgeTex, glowTex, govern, hideRest, hookKill, isElite
 40% ui/hudRim.js (4/10) missing: collectTargets, ensureDocks, measureRail, orientationchange, safeTop, setInterval
 40% ui/settings.js (20/49) missing: _getControlTypeHint, _gfxResFromSlider, _gfxResLabel, _gfxResToSlider, _settingsMarkStyle, _settingsSaveAudio, _settingsSaveAutoPause, _settingsSaveControls
 41% entities/enemyHD.js (10/24) missing: LOWMEM, bodyCopy, frameKey, glowLeft, grainPattern, hdPass, isSolid, mkCanvas
 41% modes/endless.js (23/56) missing: _aliveCount, _waveSavePending, _waveSaveTimer, biomeChanged, biomeName, bossEl, chooseTxt, clearInterval
 41% ui/languageSelect.js (13/31) missing: _langAnimId, _langDraw, _langGetSprite, _langInitParticles, _langLastFrame, _langParticles, _langResize, _langSelectMode
 41% ui/storyResult.js (10/24) missing: backBtn, bossText, i18nOnRerender, isActive, isLastLevel, levelText, nextBtn, retryBtn
 42% systems/dash.js (21/50) missing: DASH_KEY, _dashEaseInOut, _dashEaseOut, _dashHudBtn, _dashHudFill, _dashHudLabel, _dashHudLastPct, _dashHudLastUpdate
 43% core/security.js (24/55) missing: AUDIT_MS, BAKSIG_SFX, FAST_THRESHOLD, GRANDFATHER, MARK_KEY, PEND_SFX, SALT_KEY, SIG_SFX
 44% core/fixedStep.js (4/9) missing: _fixedAccumulator, _fixedFrameCount, _fixedLastRealDt, rngSetFrame, updateFn
 44% core/iap.js (31/70) missing: IAP_DONE_KEY, IAP_SIMULATOR, _findCdvPurchase, _iapActiveProduct, _iapCallCallback, _iapDoneAdd, _iapDoneHas, _iapDoneLoad
 44% entities/bullet.js (36/81) missing: SEC_WEAPON_BOSS_MUL, _bulletsUpdatePlayerInner, _getBulletTexture, _getCryoTexture, _getDiscTexture, _getFlameTexture, _getGrenadeTexture, _getRailgunTexture
 44% ui/loading.js (8/18) missing: LoadingManager, _getSprite, _initParticles, _startLoop, _stopLoop, cancelAnimationFrame, requestAnimationFrame, setStatus
 44% ui/storyLoadout.js (22/49) missing: _PISTOL_DATA, _storyGetSecondaries, allWeapons, backBtn, cardClass, closeStoryLoadout, descText, i18nOnRerender
 45% systems/weaponProcs.js (11/24) missing: _WP_TRAIL, _wpApplyDot, _wpApplySlow, _wpBarTex, _wpEndSlow, _wpEnsure, _wpHaloTex, _wpHex
 45% ui/dailyChallengeUI.js (38/84) missing: _dcResizeHandler, _dcTimerId, _dcUpdatePanelPadding, barHeight, barRect, bestEl, borderColor, bottomOffset
 47% core/orientation.js (8/17) missing: _layoutShock, applyBurst, bigChange, lastLand, lastSig, orientationchange, pendingFocus, pointercancel
 48% systems/scenery.js (14/29) missing: _hsl2rgb, _rgb2hsl, aurora, baseTex, ensureCont, finalizeScenes, getScene, hexInt
 48% ui/achievementsUI.js (23/47) missing: achClose, achOpen, achRender, achUIInit, achUpdateTabs, btnHtml, canClaim, claimAllBtn
 50% systems/companionSkills.js (10/20) missing: clearBullets, companion_arrow, companion_fire, countBullets, deathScene, drawComps, drawPiece, enemiesExist
 50% systems/evolutions.js (5/10) missing: activeTxt, evoHud, evo_active, evolutionCheckAfterRelicPickup, evolutionsStartRun
 50% systems/playerFX.js (8/16) missing: MASK_SIZE, flameTex, glintStar, hexInt, pfx_spark, sparkTex, sweepBand, tongue
 50% systems/relics.js (31/62) missing: _relicOfferBusy, _relicsPickChoices, evolutionCheckAfterRelicPickup, hpLoss, isShown, nowActive, popupEl, relic_already_owned
 50% ui/enemyPointer.js (2/4) missing: IDLE_SECONDS, RING_FRAC
 50% ui/levelup.js (41/81) missing: LEVELUP_FALLBACK, _applyRarityBonus, _clearPendingConfirm, _currentOptions, _getConfirmText, _getRateLevel, _getUpgradeIconHTML, _getUpgradeMaxLevel
 50% ui/testGrant.js (4/8) missing: HOLD_MS, pointercancel, pointerleave, pointermove
 50% ui/weaponSelect.js (14/28) missing: allWeapons, chargesText, currentBadge, currentId, currentName, dmgText, finishWeaponSelect, handleSkip
 51% ui/gameover.js (28/54) missing: MAX_ADS, _doubleRewardLabel, _runShardsEarned, _setGoExtraStat, bossEl, dblBtn, extraTxt, failTxt
 52% entities/enemyVisuals.js (36/69) missing: ENDLESS_BOSS_MAP, STORY_BOSS_MAP, _iconCtx, _origBossTex, _origEnemyTex, _origStoryBossTex, _origStoryEnTex, bodyTex
 52% systems/skinAbilities.js (9/17) missing: bloodthirst, cinder, skinAbilitiesTick, skinAbilityAbsorbHit, skinAbilityOnKill, skinGetShardMul, skinGetSpecialText, skinGetSpeedBoostMul
 54% systems/dailyChallenge.js (83/153) missing: MAX_ADS, badgeHtml, baseBuff, baseReward, bonusReward, bossEl, bossGoal, bossNum
 54% ui/daily.js (52/95) missing: _dailyRenderExtra, _dailyStartTimer, _dailyStopTimer, _dailyTimerId, canClaim, cancelBtn, claimBtn, claimDay
 55% entities/boss.js (60/108) missing: BOSS_NAMES_BY_INDEX, GUARD_SIZE, _bossWarnTxt, _getBossTexture, attackRange, auraAlpha, auraColor, baseAngle
 55% modes/story.js (62/112) missing: MAX_ADS, _storyGetExternalBonuses, allPanels, allowedEnemies, autoXpGained, bossEl, bossHpEl, bossNameEl
 55% ui/storyPanel.js (29/52) missing: _storyUI, backBtn, borderColor, endLevel, i18nOnRerender, iconHtml, isComplete, isElite
 56% entities/player.js (64/113) missing: AIM_SCREEN_MARGIN, PISTOL_RANGE, _playerApplyWeaponMeta, _wuStart, baseMaxCharges, bulletColor, bulletRadius, canFire
 58% entities/tankCannon.js (10/17) missing: aliveTanks, isCannonTank, shellDamage, wrapBulletsDraw, wrapPick, wrapStorySpawn, wrapUpdate
 59% systems/companions.js (54/91) missing: COMPANION_TEX_MARGIN, COMP_REGEN_DELAY, COMP_REGEN_PCT, COMP_RESPAWN_TIME, _compBurning, _compCollector, _compCombat, _compDmgScale
 60% systems/difficulty.js (3/5) missing: neonrift_difficulty, setInterval
 60% systems/polish.js (12/20) missing: _hudWaveLast, bannerTO, clearTimeout, doFlash, fireworks, neon_polish, requestAnimationFrame, setInterval
 61% systems/perks.js (16/26) missing: BLADES_BY_LVL, _bladeTick, _runStatsSync, _streakHud, _trackKillStats, engineDisc, gained, lvBefore
 62% ui/ngPlusUI.js (22/35) missing: btnHtml, i18nOnRerender, multsHtml, ngPlusClose, ngPlusOpen, ngPlusRender, ngPlusRenderCard, ngPlusUIInit
 63% entities/enemy.js (51/80) missing: ENEMY_TEX_MARGIN, _drawPolygon, _drawStar, _getEnemyTexture, _getGuardDotTexture, _safeDraw, _shadeHex, bossEl
 64% systems/ngplus.js (22/34) missing: canActivate, canAfford, i18nOnRerender, isCurrent, isUnlocked, ngPlusCanActivate, ngPlusGetAvailableLevels, ngPlusGetShardMultiplier
 65% systems/achievements.js (34/52) missing: achGetFilteredList, achGetReward, achInit, achStartRun, ach_achievements, ach_already_claimed, ach_no_pending, ach_not_completed
 65% systems/extras.js (43/66) missing: KIND_IDS, METEOR_R, _bannerTimer, _buildHud, _gArrow, _goldArrowHide, _goldArrowUpdate, _goldClear
 66% systems/audio.js (104/157) missing: COMP_SFX_LEVEL, _CFG_DEFAULT, _VAR_DIE, _audioAdHoldTimer, _audioBindAppState, _audioInitialized, _audioKickMusic, _audioSaveNow
 66% systems/companionArt.js (6/9) missing: drawTexture, fillAlong, metalE
 66% systems/flow.js (2/3) missing: neon_flowfx
 66% ui/ads.js (18/27) missing: _adErrorToKey, _adShowing, _adsTr, _isOnline, _lastAdTime, adsInit, hideAdOverlay, lastErr
 67% ui/info.js (56/83) missing: INFO_STORAGE_KEY, _getBossDesc, _getStoryBossDesc, _infoMakeIconCanvas, circle_cross, endlessIds, i18nOnRerender, infoClose
 68% systems/waveEvents.js (13/19) missing: _weText, isBossWave, waveEventsNeutral, waveEventsOnWave, waveEventsReset, waveEventsTrackDamage
 68% ui/adHelper.js (26/38) missing: buildPanel, closePanel, cornerL, doubledThisRun, offerDoubleRun, openPanel, refreshUI, setupGameoverBtn
 69% entities/enemyExtra.js (9/13) missing: NEW_TYPES, _drawPolygon, _drawStar, vortex_arcs_
 69% systems/expansion.js (25/36) missing: EN_INFO, LANGS_OTHER, NEW_BIOMES, _origName, _prevExtra, edPoly, hexHsl, hsl2hex
 69% systems/hazards.js (16/23) missing: clearTimeout, ensureGfx, hazardsClearGfx, hazardsUpdate, pickTarget, registerText, showAlert
 70% core/challenges.js (80/114) missing: ALL_BOSS_INDICES, ALL_ENEMY_TYPES, CHALLENGE_MODIFIERS, CHALLENGE_REWARD_MAX, CHALLENGE_REWARD_MIN, CHALLENGE_TYPES, DOUBLE_CHALLENGE_PAIRS, _CR_E0
 70% systems/companionSfx.js (7/10) missing: compSfx, decodeCtx, loadOne
 70% systems/meta.js (91/129) missing: ADPROGRESS_KEY, META_KEY, META_PRICE_PLAN, WEAPON_UPGRADE_MAX, _META_CAP_OLD, _WU_LEGACY_KEYS, _metaCapLevels, _metaOldCost
 70% systems/playerSignature.js (7/10) missing: glowLeft, neon_playersig, orbitXY
 71% ui/playGamesUI.js (5/7) missing: ensureSignedIn, pg_connecting
 75% core/config.js (298/396) missing: AUTO_PAUSE_CONFIG, DAILY_REWARDS, GAME_CONFIG, NG_PLUS_CONFIG, RANGED_TYPES, RELIC_NO_SCALE, RELIC_UNLOCK_COSTS, STORAGE_KEYS
 75% systems/waveThemes.js (28/37) missing: ROLE_KEYS, assault, chooseFormation, kamikaze, newWave, origMax, origPick, phalanx
 76% core/storyConfig.js (107/140) missing: chapterIdx, circle_cross, endlessDef, pentagon, storyDef, storyGetAllowedEnemies, storyGetDmgMult, storyGetEnemyCount
 76% entities/storyBoss.js (73/95) missing: _getStoryBossTexture, _sbShade, _sbStar, boss_special_code_lock, boss_special_darkness, boss_special_emp_blast, boss_special_freeze_breath, boss_special_inferno
 76% entities/storyEnemy.js (38/50) missing: STORY_ENEMY_MARGIN, _getEliteIconTexture, _getStoryEnemyTexture, _sePolygon, _seShadeHex, _seStar, circle_cross, pentagon
 78% ui/controlsHelp.js (18/23) missing: ensureSection, injectI18n, myKind, prevOpen, prevRefresh
 79% entities/enemyAI.js (50/63) missing: DODGERS, _dirAcc, _dirList, addI18n, ai_confused, ai_read_, ai_tip_vary, brainOf
 80% core/skinRenderers.js (8/10) missing: plateL, plateR
 80% systems/runSummary.js (4/5) missing: setInterval
 81% systems/biomebg.js (9/11) missing: Painter, neon_biomebg
 90% core/emojiIcons.js (54/60) missing: DEFAULT_COLOR, addCss, fixText, makeIcon, skippable, svgFor
 93% systems/rebalance.js (69/74) missing: arAdds, enAdds, rebalanceAll, rebalanceRelicTranslations, rebalanceRelics
100% companionSfxData.js (0/0) missing: 
100% core/icons.js (1/1) missing: 
100% entities/enemyRealistic.js (4/4) missing: 
100% musicData.js (0/0) missing: 
100% systems/playGamesIds.js (4/4) missing: 
100% ui/infoBossDescriptions.js (1/1) missing:
```
