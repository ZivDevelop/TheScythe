#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "GameFramework/Character.h"
#include "ScythePlayer.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UPointLightComponent;
class UAnimSequence;
class USoundBase;
class AScytheFoe;
class APlayerController;

enum class EScytheAct : uint8
{
	Free,
	Attack,
	Dodge,
	Charge,
	Power,
	Parry,
	Block,
	Dead
};

// The Scythe Hybrid. Fast 3-hit combo, dodge with i-frames, blood meter, Hybrid Form,
// and the Abyssal Charge (hold RMB 2s -> blink behind the target).
UCLASS()
class MYPROJECT3_API AScythePlayer : public ACharacter
{
	GENERATED_BODY()

public:
	AScythePlayer();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	// ---- Stats (read by the HUD / director) ----
	float Health = 10000.f;
	float MaxHealth = 10000.f;
	float Blood = 30.f;
	float MaxBlood = 100.f;
	int32 Combo = 0;
	float ComboTimer = 0.f;
	float Style = 0.f;
	int64 Score = 0;
	int32 Kills = 0;

	// Upgrades (picked between waves)
	float DamageMult = 1.f;
	float BloodGainMult = 1.f;
	float DodgeCooldownMult = 1.f;
	float Lifesteal = 0.f;

	float MoveSpeedMult = 1.f;
	int32 WeaponForm = 0;           // 0 twin sickles, 1 reaper (heavy), 2 bloodfang (fast, leeching)
	void ApplyMeta();               // permanent upgrades + weapon form from the save, applied at run start

	// Hybrid Form
	bool bHybrid = false;
	float HybridTimeLeft = 0.f;

	// Abyssal Charge info for the HUD
	bool IsCharging() const { return Act == EScytheAct::Charge; }
	float GetChargeTime() const { return ChargeTime; }
	static constexpr float ChargeNeeded = 2.f;
	AScytheFoe* GetChargeTarget() const;
	bool IsChargeTargetExecutable() const;
	bool IsDead() const { return Act == EScytheAct::Dead; }
	bool IsParrying() const { return Act == EScytheAct::Parry; }
	bool IsBlocking() const { return Act == EScytheAct::Block; }
	bool IsInAction() const { return Act != EScytheAct::Free && Act != EScytheAct::Dead; }
	AScytheFoe* GetLockTarget() const { return LockTarget.Get(); }

	// Set by the director while a menu / cutscene / pause owns the screen.
	bool bFrozen = false;
	float ParryFlash = 0.f;   // HUD flash on a successful parry
	float RiposteFlash = 0.f; // HUD flash on a critical riposte

	float HurtFlash = 0.f;
	float NeedBloodFlash = 0.f;

	FString GetRankName() const;
	float GetRankProgress() const;
	int32 GetRankIndex() const;

	void ApplyUpgrade(int32 Id);
	void AddBlood(float Amount);
	void AddKillReward(bool bExecuted);

	// ---- Automated playtest bot (-ScytheAutoPlay): presses the same actions a human would ----
	void SetBot(bool bOn) { bBot = bOn; }
	bool IsBot() const { return bBot; }
	FVector BotGoal = FVector::ZeroVector; // when bBotHasGoal: walk here instead of fighting
	bool bBotHasGoal = false;
	int32 BotSwings = 0;
	int32 BotDodges = 0;
	int32 BotParries = 0;
	// Bot policy, so the capture mode can film one mechanic at a time (all default to the full fighting bot).
	bool bBotCanAttack = true;
	bool bBotCanDodge = true;
	bool bBotCanParry = true;
	float BotParryChance = 0.35f; // >= 1 also parries bosses
	float BotChargeHold = 0.f;    // seconds of held charge still to press (capture mode)
	float BotBlockHold = 0.f;     // seconds of held guard still to press (capture mode)
	bool bBotBlock = false;        // capture policy: answer a wind-up by holding guard (not by a timed parry)
	float CaptureArm = 0.f;        // capture mode: camera distance override (cm)
	float CaptureYaw = 0.f;        // capture mode: orbit the camera this many degrees around the fight
	float CapturePitch = -8.f;
	bool ScriptParry = false;      // capture mode: press the parry key once on the next tick
	bool ScriptAttack = false;     // capture mode: press the attack key once on the next tick
	float DashFxTimer = 0.f;
	bool ScriptDodge = false;      // capture mode: press the dodge key once on the next tick

	static constexpr float HybridCost = 50.f;
	static constexpr float HealCost = 40.f;
	static constexpr float ChargeCost = 20.f;

private:
	// ---- Setup ----
	void LoadAssets();
	void PlayAnim(UAnimSequence* Anim, float Rate, bool bLoop, bool bForce = false);
	void UpdateLocomotionAnim();

	// ---- Input (polled; no input assets required) ----
	bool Pressed(const FKey& A, const FKey& B);
	bool Held(const FKey& A, const FKey& B) const;
	FVector GetMoveInputWorld() const;
	void UpdateLook(float Dt);
	void UpdateBot(float Dt, FVector& Move, bool& bAtk, bool& bDodge, bool& bParry);

	// ---- Actions ----
	void StartAttack();
	void DoAttackSweep();
	void StartDodge(const FVector& InputDir);
	void StartCharge();
	void StartParry();
	void StartBlock();
	void ToggleLock();
	void UpdateLockOn(float Dt);
	void ApplyCameraArm(float Dt);
	float ArmDesired = 430.f;
	void UpdateCharge(float Dt, bool bHeld);
	void ReleaseCharge();
	void StartHybrid();
	void DoHeal();
	void Die();
	void EndAct();

	AScytheFoe* FindEnemy(float Range, const FVector& Dir, float MinDot) const;
	void FaceDirection(const FVector& Dir);

	// ---- Feel ----
	void AddShake(float Amount);
	void HitStop(float RealSeconds, float Dilation);
	void EndHitStop();
	void PlayAt(USoundBase* Sound, const FVector& Loc, float Vol = 1.f, float Pitch = 1.f);
	void NotifyHud(const FVector& Loc, float Dmg, bool bCrit);
	void RestoreCollision();

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> Boom;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Cam;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Aura;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimFast;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimAtk[3];
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimCharge;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimPower;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimChargeStrike;
	float DodgeAnimRate = 1.9f;
	float ParryAnimRate = 2.2f;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimParry;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimHurt;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimDodge;
	float HurtAnimTimer = 0.f;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimBlockEnter;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimBlockHold;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> AnimBlockHit;
	float BlockHitTimer = 0.f;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> CurAnim;
	UPROPERTY(Transient) TObjectPtr<USoundBase> SndSwing[2];
	UPROPERTY(Transient) TObjectPtr<USoundBase> SndHit;
	UPROPERTY(Transient) TObjectPtr<USoundBase> SndPower;

	TWeakObjectPtr<AScytheFoe> ChargeTarget;
	TWeakObjectPtr<AScytheFoe> LockTarget;
	float ParryCooldown = 0.f;
	bool bParryHit = false;
	TMap<FKey, bool> KeyPrev;

	EScytheAct Act = EScytheAct::Free;
	float ActTime = 0.f;
	float ActDuration = 0.f;

	// attack
	int32 AttackIndex = 0;
	float SinceLastAttack = 99.f;
	bool bHitDone = false;
	bool bBuffered = false;

	// dodge
	float DodgeCooldown = 0.f;
	float DodgeIFrames = 0.f;
	FVector DodgeDir = FVector::ForwardVector;

	// charge
	float ChargeTime = 0.f;
	bool bChargeHeldPrev = false;

	// movement
	bool bShiftPrev = false;
	float ShiftDownTime = 0.f;
	float LastShiftTap = -10.f;
	bool bFastRun = false;

	// feel
	float Shake = 0.f;
	float HealCooldown = 0.f;
	float TargetFov = 90.f;
	FTimerHandle HitStopTimer;
	bool bSlowmo = false;
	FTimerHandle SlowmoTimer;

	void EndSlowmo();
	void BeginPerfectDodge();

	bool bBot = false;
	float BotAtkTimer = 0.f;
	float BotDodgeTimer = 0.f;
	float BotParryTimer = 0.f;

	TWeakObjectPtr<APlayerController> PCache;
	FVector BoomOffsetBase = FVector(0.f, 55.f, 85.f);
};
