// Tractor side of the semitrailer. Spawns (optionally) a trailer, couples and uncouples it and moves it.
//
// There is no physics joint: a joint between a wheeled vehicle and a heavy trailer stretches by
// metres while driving. The kingpin is kept on the fifth wheel instead and the trailer follows the
// tractor like a real semitrailer would (the bogie trails behind the kingpin). Up/down motion of the
// bogie, roll and ground contact are integrated here.
//
// Every machine runs this behind the tractor it sees, nothing about the pose goes over the network.
// The trailer body is kinematic everywhere, it only collides.
// The weight on the kingpin is added to the mass of the tractor while the trailer is coupled: the
// tractor sits deeper, leans more and is slower to get going and to stop, more so with a load on the
// trailer. Pushing it down with a force every step made it jump: the vehicle is predicted on the
// driver's machine and corrected by the server, and the two never apply a script force in step.
// A mass is the same on both. Drawbar trailers carry their weight themselves.
// The rest of the train is not in the tractor's mass, its suspension could not carry it. The engine
// pulls less instead, by as much as the whole train is heavier than what the tractor's mass says, the
// way vanilla lowers the pull of a damaged engine.
//
// Braking: there is no way to change the brakes of a vehicle from script. Giving the tractor speed
// back every frame while it brakes, or pushing the brake pedal in less far, both showed as a slight
// stutter on a real server: driver and server never do that in step. So the part of the train that
// its trailers don't brake themselves goes into the wheels of the tractor as mass. Heavy wheels take
// longer to stop and to spin up, without any weight on the suspension, and like the mass of the
// tractor it is a value that is the same on both machines. The engine pull allows for it.
//
// The trailer has no physics that could stop it at a house. Its body is checked against buildings,
// walls and rocks every frame instead: it slides off a little where it can, otherwise the tractor is
// held where the trailer was still free. What a truck knocks over (trees, fences) does not stop it.
//
// Coupling works like on a real fifth wheel: back the tractor under a parked trailer and the jaws
// lock once the kingpin is on the plate. Uncoupling is done at the trailer (user action), the trailer
// then stays standing on its landing legs. Coupling/uncoupling is decided by the server.
//
// Road trains: a trailer can have this component too. With m_bTowHitch it is a tow hitch at the rear
// that takes a drawbar trailer (dolly), the dolly has it as its fifth wheel. A towed trailer does not
// move its own trailer in its frame event, the tractor in front does that right after it moved it,
// so the whole train is posed in order every frame.
//
// Plain trucks get this component as a tow hitch through overrides of their vanilla prefabs
// (SSTTExpanded). The hitch point is then read from the truck's vanilla "tow_hook" action context.
// A tractor with a fifth wheel can name that context too: then a drawbar trailer (dolly) goes on its
// tow hook, a semitrailer on the fifth wheel, one trailer at a time.

[ComponentEditorProps(category: "SST/Semitrailer", description: "Tractor, spawns and tows a semitrailer")]
class SST_SemiTractorComponentClass : ScriptGameComponentClass
{
}

class SST_SemiTractorComponent : ScriptGameComponent
{
	[Attribute("", UIWidgets.ResourceNamePicker, "Trailer spawned together with the tractor", params: "et")]
	protected ResourceName m_sTrailerPrefab;

	[Attribute("0 1.37 -2.3", UIWidgets.Coords, "Kingpin position on the fifth wheel, tractor space")]
	protected vector m_vFifthWheel;

	[Attribute("70", UIWidgets.EditBox, "Max articulation angle [deg]", category: "Coupling")]
	protected float m_fMaxArticulation;

	[Attribute("15", UIWidgets.EditBox, "A bogie in the air hangs down at most this far below the fifth wheel [deg]", category: "Coupling")]
	protected float m_fMaxPitch;

	[Attribute("6", UIWidgets.EditBox, "Max roll against the tractor [deg]", category: "Coupling")]
	protected float m_fMaxRoll;

	[Attribute("0.45", UIWidgets.EditBox, "Kingpin has to be this close to the fifth wheel to lock [m]", category: "Coupling")]
	protected float m_fCoupleRadius;

	[Attribute("1.5", UIWidgets.EditBox, "Max tractor speed for coupling and uncoupling [m/s]", category: "Coupling")]
	protected float m_fCoupleSpeed;

	[Attribute("0", UIWidgets.CheckBox, "Tow hitch instead of a fifth wheel: only drawbar trailers (dolly) couple here", category: "Coupling")]
	protected bool m_bTowHitch;

	[Attribute("0", UIWidgets.EditBox, "Coupling by hand (user action) works up to this distance, 0 = what the action allows [m]", category: "Coupling")]
	protected float m_fHandCoupleRadius;

	[Attribute("", UIWidgets.EditBox, "Tow hook from this action context of the vehicle (vanilla trucks: tow_hook). With Tow hitch it replaces the fifth wheel position, without it the tractor takes drawbar trailers there as well. Empty = none", category: "Coupling")]
	protected string m_sHitchContext;

	[Attribute("0", UIWidgets.CheckBox, "Adds the weight on the kingpin to the mass of the tractor. Off: the tractor keeps the mass vanilla tuned it for; made heavier it sits deep in its springs and with ping the driver's prediction drifts from the server (it hops on its rear axles)", category: "Coupling")]
	protected bool m_bKingpinMass;

	[Attribute("0.8", UIWidgets.EditBox, "Most a semitrailer adds to the mass of the tractor, times the tractor's own mass (only with Kingpin Mass on)", category: "Coupling")]
	protected float m_fMaxKingpinLoad;

	[Attribute("1", UIWidgets.EditBox, "How much the mass of the train slows the tractor down: 1 = it pulls away like a vehicle of that mass, 0 = the train costs nothing", params: "0 1", category: "Coupling")]
	protected float m_fTrainDrag;

	[Attribute("0", UIWidgets.EditBox, "How much of the train that is not on the tractor pushes it while braking: 0 = the trailers brake themselves completely, 1 = they have no brakes at all", params: "0 1", category: "Coupling")]
	protected float m_fTrainPush;

	[Attribute("1", UIWidgets.CheckBox, "The trailer stops at buildings, walls and rocks and holds the tractor there", category: "Coupling")]
	protected bool m_bObstacles;

	protected vector m_vHitch;			// tow hook of a tractor that also has a fifth wheel
	protected bool m_bHasHitch;
	protected vector m_vCouple;			// where the current trailer hangs: fifth wheel or tow hook

	[RplProp(onRplName: "OnTrailerChanged")]
	protected RplId m_TrailerId;

	// What the trailer does at a wall is decided on the server, which alone can stop the truck. While
	// the trailer touches something the clients get the angle it has there and follow it.
	[RplProp(onRplName: "OnContactChanged")]
	protected int m_iContact;			// TOUCH_FREE, TOUCH_SLID or TOUCH_HELD
	[RplProp(onRplName: "OnContactChanged")]
	protected float m_fContactAngle;	// trailer to what tows it [rad]
	[RplProp()]
	protected float m_fContactAway;		// compass direction the kingpin must not go on in while held [rad]


	protected IEntity m_Trailer;
	protected SST_SemiTrailerComponent m_TrailerComp;
	protected BaseLightManagerComponent m_Lights;
	protected IEntity m_LightsOwner;
	protected float m_fLightTimer;

	// trailer simulation, runs on every machine
	protected bool m_bHasState;
	protected vector m_vBogie;			// only x/z are used
	protected vector m_vHeading;
	protected float m_fAxleY;
	protected float m_fAxleVel;
	protected float m_fRoll;
	protected float m_fRollVel;
	protected float m_fPitch;
	protected vector m_vLastKingpin;
	protected vector m_vKingOffset;		// eases the kingpin onto the plate after coupling
	protected float m_fScanTimer;
	protected float m_fTippedTime;
	protected float m_fOwnMass;			// mass of the tractor without a trailer [kg]
	protected float m_fCarriedMass;		// weight of the trailer on the fifth wheel that is in the tractor's mass now [kg]
	protected float m_fPull = 1;		// part of its pull the engine has left with the train behind it
	protected bool m_bEngineChecked;
	protected VehicleWheeledSimulation m_Engine;
	protected SCR_VehicleDamageManagerComponent m_EngineDamage;
	protected ref array<float> m_aComp = {};
	protected ref array<float> m_aWheelGround = {};
	protected ref array<float> m_aWheelGroundLast = {};	// ground under the wheels in the frame before
	protected float m_fFrameDone = 1;

	// braking
	protected float m_fWheelLoad;			// mass of the train that is in the wheels of the tractor now [kg]
	protected bool m_bTyreDrag;				// drag of shot trailer tyres is on our wheels
	protected ref array<float> m_aDragBase = {};	// rolling drag of each wheel of ours without the trailers (its own damage)
	protected ref array<float> m_aDragSet = {};	// what we set last, vanilla changed it when it differs

	// curves
	protected bool m_bCurveKnown;
	protected vector m_vCurveBogie;			// bogie and heading of the frame before
	protected vector m_vCurveHeading;
	protected float m_fLateral;				// sideways acceleration of the trailer in the curve, + = pushed to the left [m/s2]
	protected float m_fLeanArm;				// height of its centre of mass above the axles [m]

	// obstacles
	protected bool m_bFreeKnown;			// the trailer stood free at the pose below
	protected vector m_vFreeKingpin;
	protected vector m_vFreeHeading;
	protected float m_fFreePitch;
	protected float m_fFreeRoll;
	protected vector m_vCheckedKingpin;		// pose of the last check
	protected vector m_vCheckedHeading;
	protected int m_iSlideSide = 1;
	protected int m_iTouch;					// what the last check found
	protected float m_fTouchTime;			// the clients keep following for a moment after the last touch [s]
	protected vector m_vAway;				// direction the kingpin is held against
	protected bool m_bContactNew;			// client: the server sent a new angle
	protected float m_fFollowTurn;			// client: what the trailer still has to turn to stand as on the server [rad]
	protected float m_fTrailerMass;			// trailer with its load, this frame [kg]
	protected float m_fStaticCompression;	// where its springs carry that mass [m]
	protected float m_fTeleportDist = TELEPORT_DIST;
	protected ref array<float> m_aPointGround = {};
	protected ref array<float> m_aPointPen = {};

	protected static IEntity s_TraceTractor;
	protected static IEntity s_TraceTrailer;
	protected static IEntity s_TraceTowed;
	protected static ref array<SST_SemiTractorComponent> s_aTractors = {};

	static const int MAX_CHAIN = 64;			// links behind a tractor at most; stops the loops if a chain ever closes to a ring
	static const float LIGHT_INTERVAL = 0.1;
	static const float MAX_STEP = 0.004;
	static const float GRAVITY = 9.81;
	static const float WHEEL_STEP = 250;		// the mass in the wheels follows the load in steps of this [kg]
	static const float MASS_STEP = 100;			// the tractor's mass follows the load in steps of this [kg]
	static const float TELEPORT_DIST = 6;
	static const float NO_GROUND = -1000000;
	static const float IN_OBSTACLE = -1000;		// marks a body point that is inside a wall or under a roof
	static const float MAX_LATERAL = 5;			// more sideways acceleration than this and the tyres would slide [m/s2]
	static const float SLIDE_STEP = 0.5;		// a trailer against a wall turns about its kingpin in steps of [deg]
	static const float SLIDE_FINE = 2;			// single steps up to here, double ones further out [deg]
	static const float SLIDE_REACH = 5;			// looks this far to either side for a heading that is free [deg]
	static const int TOUCH_FREE = 0;
	static const int TOUCH_SLID = 1;			// slides along something
	static const int TOUCH_HELD = 2;			// stands against it, the truck is held
	static const float CONTACT_LINGER = 0.5;	// clients follow the server this long after the last touch [s]
	static const float CONTACT_ANGLE = 0.002;	// and hear of a change from here on [rad]
	static const float FOLLOW_GAIN = 10;		// they turn their trailer to the angle of the server this fast [1/s]
	static const int SLIDE_REFINE = 3;			// halves the last step this often, so the trailer stays at the wall
	static const float HOLD_SPEED = 0.5;		// a held tractor goes back to where the trailer was free at most this fast [m/s]
	static const float GROUND_EDGE = 0.5;		// ground that changes more than this in a frame is an edge, not a slope [m]
	static const float TIPPED_UP = 0.34;		// up axis this low = more than ~70 deg over
	static const float TIPPED_TIME = 0.5;

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);

		SetEventMask(owner, EntityEvent.INIT | EntityEvent.POSTFRAME);

		if (GetGame() && GetGame().InPlayMode())
			s_aTractors.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	override event bool OnTicksOnRemoteProxy()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		if (!m_sHitchContext.IsEmpty())
		{
			ActionsManagerComponent actions = ActionsManagerComponent.Cast(owner.FindComponent(ActionsManagerComponent));
			UserActionContext context;
			if (actions)
				context = actions.GetContext(m_sHitchContext);

			vector mat[4];
			if (context && context.GetTransformationModel(mat))
			{
				if (m_bTowHitch)
				{
					m_vFifthWheel = mat[3];
				}
				else
				{
					m_vHitch = mat[3];
					m_bHasHitch = true;
				}
			}

		}

		if (GetGame().InPlayMode() && Replication.IsServer() && !m_sTrailerPrefab.IsEmpty())
			GetGame().GetCallqueue().CallLater(SpawnTrailer, 100, false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		s_aTractors.RemoveItem(this);

		// the trailer stays where it is; a child would be deleted with us
		IEntity trailer = GetTrailer();
		DetachTrailer();
		if (trailer && !trailer.IsDeleted() && Replication.IsServer() && GetGame() && GetGame().InPlayMode())
			Uncouple();

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnTrailer()
	{
		IEntity owner = GetOwner();
		if (!owner || m_Trailer || m_sTrailerPrefab.IsEmpty())
			return;

		Resource res = Resource.Load(m_sTrailerPrefab);
		if (!res || !res.IsValid())
			return;

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		owner.GetWorldTransform(params.Transform);
		params.Transform[3] = owner.CoordToParent(m_vFifthWheel);

		IEntity trailer = GetGame().SpawnEntityPrefab(res, owner.GetWorld(), params);
		if (!trailer)
			return;

		// the trailer has to exist wherever the tractor exists
		RplComponent rpl = RplComponent.Cast(trailer.FindComponent(RplComponent));
		if (rpl)
		{
			rpl.EnableSpatialRelevancy(false);
			rpl.EnableStreaming(false);
		}

		Couple(trailer);
	}

	//------------------------------------------------------------------------------------------------
	//! Server only
	bool Couple(IEntity trailer)
	{
		if (!Replication.IsServer() || !trailer || GetTrailer())
			return false;

		SST_SemiTrailerComponent comp = SST_SemiTrailerComponent.Cast(trailer.FindComponent(SST_SemiTrailerComponent));
		RplComponent rpl = RplComponent.Cast(trailer.FindComponent(RplComponent));
		if (!comp || !rpl || comp.GetTractor() || comp.IsWrecked() || !CanTow(trailer))
			return false;

		IEntity owner = GetOwner();
		m_Trailer = trailer;
		m_TrailerComp = comp;
		m_TrailerId = rpl.Id();
		m_bHasState = false;

		comp.OnCoupled(owner);
		Replication.BumpMe();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Server only
	void Uncouple()
	{
		if (!Replication.IsServer() || !GetTrailer())
			return;

		if (!m_TrailerComp)
			m_TrailerComp = SST_SemiTrailerComponent.Cast(m_Trailer.FindComponent(SST_SemiTrailerComponent));

		// it parks in world space
		DetachTrailer();

		if (m_TrailerComp)
			m_TrailerComp.OnUncoupled(GetOwner());

		m_TrailerId = RplId.Invalid();
		ClearTrailer();
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTrailerChanged()
	{
		// may come along with the other properties of this component, only another trailer resets us
		if (m_Trailer && m_TrailerId.IsValid())
		{
			RplComponent rpl = RplComponent.Cast(m_Trailer.FindComponent(RplComponent));
			if (rpl && rpl.Id() == m_TrailerId)
				return;
		}

		ClearTrailer();
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearTrailer()
	{
		DetachTrailer();

		if (m_TrailerComp && m_TrailerComp.GetTractor() == GetOwner())
		{
			m_TrailerComp.SetTractor(null);
			m_TrailerComp.SwitchLightsOff();
		}

		m_Trailer = null;
		m_TrailerComp = null;
		m_bHasState = false;
		m_bFreeKnown = false;
		m_bCurveKnown = false;
		m_iTouch = TOUCH_FREE;
		m_fTouchTime = 0;
		m_bContactNew = false;
		m_fFollowTurn = 0;
		if (Replication.IsServer())
			m_iContact = TOUCH_FREE;
	}

	//------------------------------------------------------------------------------------------------
	//! While coupled the trailer hangs in our hierarchy on the clients. With ping the engine moves the
	//! driver's tractor once more after EOnPostFrame (the server correcting its prediction; measured
	//! up to ~0.35 m at 64 km/h in most frames) and only what hangs in its hierarchy goes along, the way
	//! vanilla keeps seats and turrets on a vehicle (LAV25_turret_base.et: its own kinematic collision
	//! body, a child of the vehicle). ApplyPose sets the trailer relative to us.
	//! Not on the server, nothing corrects the tractor there.
	protected void AttachTrailer(IEntity owner, IEntity trailer)
	{
		// already ours, or something else carries it
		if (Replication.IsServer() || trailer.GetParent())
			return;

		owner.AddChild(trailer, -1, EAddChildFlags.AUTO_TRANSFORM | EAddChildFlags.RECALC_LOCAL_TRANSFORM);
	}

	//------------------------------------------------------------------------------------------------
	//! Out of our hierarchy, staying where it is, and colliding with vehicles again
	protected void DetachTrailer()
	{
		if (m_TrailerComp)
			m_TrailerComp.SetVehicleCollision(true);

		IEntity owner = GetOwner();
		if (owner && m_Trailer && !m_Trailer.IsDeleted() && m_Trailer.GetParent() == owner)
			owner.RemoveChild(m_Trailer, true);
	}

	//------------------------------------------------------------------------------------------------
	//! e is entity or hangs somewhere below it. Coupled trailers hang below their tractor, so the root
	//! parent of a trailer part is the vehicle at the front of the train, not the trailer.
	static bool IsPartOf(IEntity e, IEntity entity)
	{
		if (!entity)
			return false;

		while (e)
		{
			if (e == entity)
				return true;

			e = e.GetParent();
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The trailer e belongs to: e or the nearest parent with a SST_SemiTrailerComponent, null if none
	static SST_SemiTrailerComponent FindTrailerOf(IEntity e)
	{
		while (e)
		{
			SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(e.FindComponent(SST_SemiTrailerComponent));
			if (trailer)
				return trailer;

			e = e.GetParent();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! The vehicle at the front of the train this entity is in (the entity itself when nothing tows it)
	static IEntity GetChainHead(IEntity entity)
	{
		for (int i = 0; i < MAX_CHAIN && entity; i++)
		{
			SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(entity.FindComponent(SST_SemiTrailerComponent));
			if (!trailer || !trailer.GetTractor())
				return entity;

			entity = trailer.GetTractor();
		}

		return entity;
	}

	//------------------------------------------------------------------------------------------------
	//! The driver's machine: it predicts the vehicle and the server corrects it. Vanilla simulates a
	//! vehicle where it is the authority or the owner proxy (SCR_PushVehicleAction.ApplyForce).
	protected static bool IsPredictedHere(IEntity vehicle)
	{
		RplComponent rpl = RplComponent.Cast(vehicle.FindComponent(RplComponent));
		return rpl && rpl.IsOwnerProxy();
	}

	//------------------------------------------------------------------------------------------------
	//! Is the owner a trailer that something tows right now
	protected bool IsTowed(IEntity owner)
	{
		SST_SemiTrailerComponent trailer = SST_SemiTrailerComponent.Cast(owner.FindComponent(SST_SemiTrailerComponent));
		return trailer && trailer.GetTractor() != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Fifth wheel takes semitrailers, a tow hitch takes drawbar trailers. Never ourselves or a
	//! trailer that is part of the train in front of us.
	bool CanTow(IEntity trailer)
	{
		IEntity owner = GetOwner();
		SST_SemiTrailerComponent comp = SST_SemiTrailerComponent.Cast(trailer.FindComponent(SST_SemiTrailerComponent));
		if (!comp || trailer == owner)
			return false;

		bool drawbar = comp.HasDrawbar();
		if (m_bTowHitch != drawbar && !(drawbar && m_bHasHitch))
			return false;

		IEntity entity = owner;
		for (int i = 0; i < MAX_CHAIN && entity; i++)
		{
			SST_SemiTrailerComponent towed = SST_SemiTrailerComponent.Cast(entity.FindComponent(SST_SemiTrailerComponent));
			if (!towed)
				break;

			entity = towed.GetTractor();
			if (entity == trailer)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Fifth wheel (kingpin of a semitrailer on us), tractor space
	vector GetFifthWheelPos()
	{
		return m_vFifthWheel;
	}

	//------------------------------------------------------------------------------------------------
	//! Where a trailer of this kind hangs on us, tractor space
	protected vector CouplePoint(bool drawbar)
	{
		if (drawbar && m_bHasHitch && !m_bTowHitch)
			return m_vHitch;

		return m_vFifthWheel;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasDrawbar(IEntity trailer)
	{
		SST_SemiTrailerComponent comp = SST_SemiTrailerComponent.Cast(trailer.FindComponent(SST_SemiTrailerComponent));
		return comp && comp.HasDrawbar();
	}

	//------------------------------------------------------------------------------------------------
	//! A trailer has no moving physics of its own, the head of the train has the speed
	float GetSpeed()
	{
		Physics phys = GetChainHead(GetOwner()).GetPhysics();
		if (!phys)
			return 0;

		return phys.GetVelocity().Length();
	}

	//------------------------------------------------------------------------------------------------
	float GetHandCoupleRadius()
	{
		return m_fHandCoupleRadius;
	}

	//------------------------------------------------------------------------------------------------
	bool CanCoupleNow()
	{
		return GetSpeed() <= m_fCoupleSpeed;
	}

	//------------------------------------------------------------------------------------------------
	//! Is the kingpin of this trailer on (or close to) our fifth wheel
	bool IsInCouplingRange(IEntity trailer, float radius)
	{
		if (!CanTow(trailer))
			return false;

		IEntity owner = GetOwner();
		vector plate = owner.CoordToParent(CouplePoint(HasDrawbar(trailer)));
		vector kingpin = trailer.GetOrigin();
		if (vector.DistanceXZ(plate, kingpin) > radius)
			return false;

		// a parked trailer sits a bit lower, the plate lifts it. A parked dolly rests its drawbar eye on
		// the leg 0.3 m above the ground, vanilla tow hooks are at 0.9 (M923A1) and 1.0 m (Ural-4320):
		// the drawbar is lifted onto the hook
		float dy = kingpin[1] - plate[1];
		float lowest = -0.6;
		if (HasDrawbar(trailer))
			lowest = -1.0;

		if (dy < lowest || dy > 0.3)
			return false;

		vector fwd = owner.GetTransformAxis(2);
		vector trailerFwd = trailer.GetTransformAxis(2);
		fwd[1] = 0;
		trailerFwd[1] = 0;
		fwd.Normalize();
		trailerFwd.Normalize();
		return vector.Dot(fwd, trailerFwd) > 0.7;
	}

	//------------------------------------------------------------------------------------------------
	//! Free tractor with its fifth wheel under the kingpin of the given trailer (by hand). The hand
	//! coupling radius of a tractor is for drawbar trailers only, a semitrailer has to be on the plate.
	static SST_SemiTractorComponent FindTractorFor(IEntity trailer, float radius)
	{
		bool drawbar = HasDrawbar(trailer);
		foreach (SST_SemiTractorComponent tractor : s_aTractors)
		{
			if (!tractor || tractor.GetTrailer())
				continue;

			float r = radius;
			if (drawbar)
				r = Math.Max(r, tractor.GetHandCoupleRadius());

			if (tractor.IsInCouplingRange(trailer, r))
				return tractor;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Game master: the free tractor whose fifth wheel (or tow hook) is nearest to the kingpin (or
	//! drawbar eye) of the trailer, within radius. How they stand doesn't matter, coupling lines the
	//! trailer up behind it (InitState, ResetState).
	static SST_SemiTractorComponent FindNearestTractor(IEntity trailer, float radius)
	{
		vector kingpin = trailer.GetOrigin();
		SST_SemiTractorComponent nearest;
		float nearestDist = radius;
		foreach (SST_SemiTractorComponent tractor : s_aTractors)
		{
			if (!tractor || tractor.GetTrailer() || tractor.IsDestroyed() || !tractor.CanTow(trailer))
				continue;

			float dist = vector.Distance(tractor.GetCouplePointFor(trailer), kingpin);
			if (dist <= nearestDist)
			{
				nearest = tractor;
				nearestDist = dist;
			}
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the kingpin (or drawbar eye) of this trailer would hang on us, world space
	vector GetCouplePointFor(IEntity trailer)
	{
		return GetOwner().CoordToParent(CouplePoint(HasDrawbar(trailer)));
	}

	//------------------------------------------------------------------------------------------------
	bool IsDestroyed()
	{
		DamageManagerComponent damage = DamageManagerComponent.Cast(GetOwner().FindComponent(DamageManagerComponent));
		return damage && damage.GetState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! Server: lock the jaws when we back under a parked trailer
	protected void ScanForTrailer(IEntity owner, float timeSlice)
	{
		m_fScanTimer += timeSlice;
		if (m_fScanTimer < 0.25)
			return;

		m_fScanTimer = 0;
		if (!CanCoupleNow())
			return;

		array<SST_SemiTrailerComponent> trailers = SST_SemiTrailerComponent.GetAll();
		foreach (SST_SemiTrailerComponent comp : trailers)
		{
			if (!comp || comp.GetTractor() || comp.IsWrecked())
				continue;

			IEntity trailer = comp.GetOwner();
			vector plate = owner.CoordToParent(CouplePoint(comp.HasDrawbar()));
			float dist = vector.DistanceXZ(plate, trailer.GetOrigin());
			if (dist > 20)
				continue;

			// just uncoupled from us, wait until we drove away
			if (comp.IsBlockedFor(owner))
			{
				if (dist > 2.5)
					comp.ClearBlock();

				continue;
			}

			if (IsInCouplingRange(trailer, m_fCoupleRadius) && Couple(trailer))
				return;
		}
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetTrailer()
	{
		if (!m_Trailer && m_TrailerId.IsValid())
		{
			RplComponent rpl = RplComponent.Cast(Replication.FindItem(m_TrailerId));
			if (rpl)
				m_Trailer = rpl.GetEntity();
		}

		return m_Trailer;
	}

	//------------------------------------------------------------------------------------------------
	//! After the physics update: in EOnFrame the tractor has not moved yet this frame, the trailer
	//! would hang one frame behind it. That is speed * frame time, half a metre at 100 km/h and
	//! changing with every frame, so the trailer jerks against the truck at speed.
	//------------------------------------------------------------------------------------------------
	override void EOnPostFrame(IEntity owner, float timeSlice)
	{
		// moved by the tractor in front, which updates us right after that
		if (IsTowed(owner))
			return;

		UpdateTrain(owner, timeSlice, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Move our trailer, then let it move its own one
	protected void UpdateTrain(IEntity owner, float timeSlice, int depth)
	{
		Tow(owner, timeSlice);

		IEntity trailer = GetTrailer();
		if (!trailer || depth >= MAX_CHAIN)
			return;

		SST_SemiTractorComponent next = SST_SemiTractorComponent.Cast(trailer.FindComponent(SST_SemiTractorComponent));
		if (next)
			next.UpdateTrain(trailer, timeSlice, depth + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void Tow(IEntity owner, float timeSlice)
	{
		IEntity trailer = GetTrailer();
		if (!trailer)
		{
			CarryMass(owner, 0);
			LoadWheels(owner, 0);
			SetPull(owner, 1);
			SetTyreDrag(owner, 0, 0);
			if (Replication.IsServer() && GetGame().InPlayMode())
				ScanForTrailer(owner, timeSlice);

			return;
		}

		if (!m_TrailerComp)
		{
			m_TrailerComp = SST_SemiTrailerComponent.Cast(trailer.FindComponent(SST_SemiTrailerComponent));
			if (!m_TrailerComp)
				return;
		}

		// a truck on its side or back drops the trailer, the trailer can't roll over with it
		if (Replication.IsServer() && IsTipped(owner, timeSlice))
		{
			Uncouple();
			return;
		}

		m_TrailerComp.SetTractor(owner);
		AttachTrailer(owner, trailer);

		// On the driver's machine the trailer doesn't collide with vehicles. When the server corrects
		// the driver's prediction, the engine puts the truck back where the server had it (speed x ping
		// behind, 9 m at 200 km/h with 160 ms) and replays the last inputs. The trailer stays where it
		// is, so the truck drove into the colliders around the trailer's axles and was thrown up.
		m_TrailerComp.SetVehicleCollision(!IsPredictedHere(GetChainHead(owner)));

		// in a road train every trailer takes the lights of the vehicle at the front
		m_fLightTimer += timeSlice;
		if (m_fLightTimer >= LIGHT_INTERVAL)
		{
			m_fLightTimer = 0;
			IEntity head = GetChainHead(owner);
			if (head != m_LightsOwner)
			{
				m_LightsOwner = head;
				m_Lights = BaseLightManagerComponent.Cast(head.FindComponent(BaseLightManagerComponent));
			}

			m_TrailerComp.SyncLights(head, m_Lights);
		}

		// Every machine simulates the trailer behind the truck it sees, so nothing has to go over the
		// network while driving and the trailer always matches the local truck.
		m_TrailerComp.SetSimulated(true);
		m_vCouple = CouplePoint(m_TrailerComp.HasDrawbar());

		// a fast truck covers several metres in a long frame, that is no teleport
		m_fTeleportDist = TELEPORT_DIST + GetSpeed() * timeSlice * 1.5;

		// the load does not change within a frame
		m_fTrailerMass = m_TrailerComp.GetMass();
		m_fStaticCompression = m_TrailerComp.GetStaticCompression();
		m_fLeanArm = m_TrailerComp.GetLeanArm();

		if (timeSlice > 0)
		{
			int steps = Math.Ceil(timeSlice / MAX_STEP);
			if (steps < 1)
				steps = 1;
			else if (steps > 40)
				steps = 40;

			float dt = timeSlice / steps;
			for (int i = 0; i < steps; i++)
			{
				// how far this frame has got after this sub step, 0..1
				m_fFrameDone = i + 1;
				m_fFrameDone /= steps;
				Step(owner, trailer, dt, i == 0);
			}
		}

		StopAtObstacles(owner, trailer, timeSlice);
		FeelCurve(timeSlice);

		CarryMass(owner, KingpinMass(owner));
		LoadWheels(owner, PushingMass(owner));
		SetPull(owner, TrainPull(owner));

		float dragLeft = 0;
		float dragRight = 0;
		m_TrailerComp.GetTrainTyreDrag(dragLeft, dragRight);
		SetTyreDrag(owner, dragLeft, dragRight);

		ApplyPose(owner, trailer);
	}

	//------------------------------------------------------------------------------------------------
	//! How hard the curve the bogie drives pushes the trailer sideways: its speed times how fast it
	//! turns. Smoothed, the heading of one frame alone is too rough.
	protected void FeelCurve(float timeSlice)
	{
		if (!m_bHasState || timeSlice <= 0)
			return;

		if (m_bCurveKnown)
		{
			vector moved = m_vBogie - m_vCurveBogie;
			moved[1] = 0;
			float speed = vector.Dot(moved, m_vHeading) / timeSlice;
			float turn = SignedAngle(m_vCurveHeading, m_vHeading) / timeSlice;
			float lateral = Math.Clamp(speed * turn, -MAX_LATERAL, MAX_LATERAL);
			m_fLateral += (lateral - m_fLateral) * Math.Clamp(timeSlice * 5, 0, 1);
		}
		else
		{
			m_fLateral = 0;
		}

		m_bCurveKnown = true;
		m_vCurveBogie = m_vBogie;
		m_vCurveHeading = m_vHeading;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the trailer out of buildings, walls and rocks. Where turning it a little about the kingpin
	//! gets it free it slides along, otherwise the tractor is held where the trailer was last free.
	//! Only the server looks and decides, see m_iContact.
	protected void StopAtObstacles(IEntity owner, IEntity trailer, float timeSlice)
	{
		if (!m_bObstacles || !m_bHasState)
			return;

		if (!Replication.IsServer())
		{
			FollowServer(owner, timeSlice);
			return;
		}

		CheckObstacles(owner, trailer, timeSlice);
		TellClients(owner, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckObstacles(IEntity owner, IEntity trailer, float timeSlice)
	{
		// nothing moved since the last look
		vector kingpin = owner.CoordToParent(m_vCouple) + m_vKingOffset;
		if (vector.DistanceSq(kingpin, m_vCheckedKingpin) < 0.000025 && vector.Dot(m_vHeading, m_vCheckedHeading) > 0.999999)
			return;

		m_vCheckedKingpin = kingpin;
		m_vCheckedHeading = m_vHeading;

		vector mins, maxs;
		m_TrailerComp.GetBodyBox(mins, maxs);
		if (!IsBlocked(owner, trailer, kingpin, m_vHeading, m_fPitch, m_fRoll, mins, maxs))
		{
			m_iTouch = TOUCH_FREE;
			RememberFree(kingpin);
			return;
		}

		m_iTouch = TOUCH_SLID;

		if (SlideOff(owner, trailer, kingpin, mins, maxs, SLIDE_REACH))
			return;

		if (!m_bFreeKnown)
			return;

		vector away = kingpin - m_vFreeKingpin;
		away[1] = 0;
		float dist = away.Length();
		if (dist < 0.002)
			return;

		// something got in the way where the trailer stood free (a wreck, a door): nowhere to go back to.
		// Checked as it stood then, a trailer that leans or nods a little since is not in the way of itself.
		if (IsBlocked(owner, trailer, m_vFreeKingpin, m_vFreeHeading, m_fFreePitch, m_fFreeRoll, mins, maxs))
		{
			m_bFreeKnown = false;
			return;
		}

		m_iTouch = TOUCH_HELD;
		m_vAway = away / dist;
		HoldTractor(owner, kingpin, m_vAway, dist, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	//! Server: while the trailer touches something the clients get its angle, and whether the truck is held
	protected void TellClients(IEntity owner, float timeSlice)
	{
		if (m_iTouch == TOUCH_FREE)
			m_fTouchTime = Math.Max(m_fTouchTime - timeSlice, 0);
		else
			m_fTouchTime = CONTACT_LINGER;

		int contact = TOUCH_FREE;
		if (m_iTouch == TOUCH_HELD)
			contact = TOUCH_HELD;
		else if (m_fTouchTime > 0)
			contact = TOUCH_SLID;

		if (contact == TOUCH_FREE)
		{
			if (m_iContact == TOUCH_FREE)
				return;

			m_iContact = TOUCH_FREE;
			Replication.BumpMe();
			return;
		}

		vector tractorFwd = owner.GetTransformAxis(2);
		tractorFwd[1] = 0;
		tractorFwd.Normalize();
		float angle = SignedAngle(tractorFwd, m_vHeading);
		float away = m_fContactAway;
		if (contact == TOUCH_HELD)
			away = Math.Atan2(m_vAway[0], m_vAway[2]);

		// only what changed goes over the network
		if (contact == m_iContact && Math.AbsFloat(angle - m_fContactAngle) < CONTACT_ANGLE && Math.AbsFloat(away - m_fContactAway) < CONTACT_ANGLE)
			return;

		m_iContact = contact;
		m_fContactAngle = angle;
		m_fContactAway = away;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnContactChanged()
	{
		m_bContactNew = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Client: the trailer takes the angle it has on the server while it touches something there. Two
	//! machines that each looked for themselves came to different answers, and the truck was held by
	//! the server against a trailer that stood free on the client.
	protected void FollowServer(IEntity owner, float timeSlice)
	{
		if (m_iContact == TOUCH_FREE && !m_bContactNew && Math.AbsFloat(m_fFollowTurn) < 0.0001)
			return;

		vector tractorFwd = owner.GetTransformAxis(2);
		tractorFwd[1] = 0;
		tractorFwd.Normalize();
		vector kingpin = owner.CoordToParent(m_vCouple) + m_vKingOffset;

		// The angles come a few times a second. What the trailer is off by is turned in over the next
		// frames and in between it goes on as the truck moves, or it would stand and jump by turns.
		if (m_bContactNew)
		{
			m_bContactNew = false;
			if (m_iContact != TOUCH_FREE)
				m_fFollowTurn = m_fContactAngle - SignedAngle(tractorFwd, m_vHeading);
		}

		float turn = m_fFollowTurn * Math.Clamp(timeSlice * FOLLOW_GAIN, 0, 1);
		m_fFollowTurn -= turn;
		m_vHeading = RotateY(m_vHeading, turn);
		m_vBogie = kingpin - m_vHeading * m_TrailerComp.GetKingpinToBogie();

		// the driver's own machine takes the speed into the wall out of what it predicts
		if (m_iContact == TOUCH_HELD)
			HoldTractor(owner, kingpin, Vector(Math.Sin(m_fContactAway), 0, Math.Cos(m_fContactAway)), 0, timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	//! Slides the trailer off: turns it about the kingpin to the nearest heading within reach [deg]
	//! that is free, the side of the last time first.
	//! The reach does not depend on the frame time. Server and clients run at different rates and each
	//! has to find the free heading for the place the truck is at, or one of them leaves its trailer in
	//! the wall while the other has let the truck go on.
	protected bool SlideOff(IEntity owner, IEntity trailer, vector kingpin, vector mins, vector maxs, float reach)
	{
		vector tractorFwd = owner.GetTransformAxis(2);
		tractorFwd[1] = 0;
		tractorFwd.Normalize();
		float maxArt = m_fMaxArticulation * Math.DEG2RAD;
		float length = m_TrailerComp.GetKingpinToBogie();

		float angle = 0;
		while (angle < reach)
		{
			// single steps near the heading it has, double ones further out
			float step = SLIDE_STEP;
			if (angle >= SLIDE_FINE)
				step = SLIDE_STEP * 2;

			angle += step;

			for (int k = 0; k < 2; k++)
			{
				int side = m_iSlideSide;
				if (k == 1)
					side = -side;

				vector heading = RotateY(m_vHeading, side * angle * Math.DEG2RAD);
				if (Math.AbsFloat(SignedAngle(tractorFwd, heading)) > maxArt)
					continue;

				if (IsBlocked(owner, trailer, kingpin, heading, m_fPitch, m_fRoll, mins, maxs))
					continue;

				// Back towards the wall: the least turn that is free, so the trailer does not jump by
				// the width of a step.
				float blockedAngle = angle - step;
				float freeAngle = angle;
				for (int n = 0; n < SLIDE_REFINE; n++)
				{
					float middle = (blockedAngle + freeAngle) * 0.5;
					vector closer = RotateY(m_vHeading, side * middle * Math.DEG2RAD);
					if (IsBlocked(owner, trailer, kingpin, closer, m_fPitch, m_fRoll, mins, maxs))
					{
						blockedAngle = middle;
					}
					else
					{
						freeAngle = middle;
						heading = closer;
					}
				}

				m_iSlideSide = side;
				m_vHeading = heading;
				m_vBogie = kingpin - heading * length;
				m_vCheckedHeading = heading;
				RememberFree(kingpin);
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void RememberFree(vector kingpin)
	{
		m_bFreeKnown = true;
		m_vFreeKingpin = kingpin;
		m_vFreeHeading = m_vHeading;
		m_fFreePitch = m_fPitch;
		m_fFreeRoll = m_fRoll;
	}

	//------------------------------------------------------------------------------------------------
	//! Is something solid in the body of the trailer when it stands at this kingpin with this heading
	protected bool IsBlocked(IEntity tractor, IEntity trailer, vector kingpin, vector heading, float pitch, float roll, vector mins, vector maxs)
	{
		vector pose[4];
		SST_SemiTrailerComponent.MakePose(heading, pitch, roll, kingpin, pose);

		// box at a place, as vanilla checks whether a vehicle fits where it is to spawn
		TraceOBB param = new TraceOBB();
		param.Mat[0] = pose[0];
		param.Mat[1] = pose[1];
		param.Mat[2] = pose[2];
		param.Start = kingpin;
		param.Mins = mins;
		param.Maxs = maxs;
		param.Flags = TraceFlags.ENTS;
		param.LayerMask = EPhysicsLayerDefs.VehicleCast;

		s_TraceTractor = tractor;
		s_TraceTrailer = trailer;
		s_TraceTowed = m_TrailerComp.GetTowedTrailer();
		float result = tractor.GetWorld().TracePosition(param, ObstacleFilter);
		return result < 0 || param.TraceEnt != null;
	}

	//------------------------------------------------------------------------------------------------
	//! Only what stands firm: no vehicles, trailers or people, and nothing a truck knocks over
	protected static bool ObstacleFilter(notnull IEntity e)
	{
		if (IsPartOf(e, s_TraceTractor) || IsPartOf(e, s_TraceTrailer) || IsPartOf(e, s_TraceTowed))
			return false;

		IEntity root = e.GetRootParent();

		if (ChimeraCharacter.Cast(root) || Vehicle.Cast(root) || root.FindComponent(SST_SemiTrailerComponent))
			return false;

		// trees, fences, poles
		if (SCR_DestructibleEntity.Cast(e) || e.FindComponent(SCR_DestructionDamageManagerComponent))
			return false;

		Physics phys = e.GetPhysics();
		return !phys || !phys.IsDynamic();
	}

	//------------------------------------------------------------------------------------------------
	//! The trailer is against something and can't give way: the vehicle at the front of the train
	//! loses the speed that takes the kingpin further in and eases back to where the trailer was
	//! free. Only where that vehicle is simulated, like the vanilla push vehicle action.
	protected void HoldTractor(IEntity owner, vector kingpin, vector away, float dist, float timeSlice)
	{
		IEntity head = GetChainHead(owner);
		Physics phys = head.GetPhysics();
		if (!phys || !phys.IsDynamic())
			return;

		RplComponent rpl = RplComponent.Cast(head.FindComponent(RplComponent));
		if (!rpl || rpl.Role() != RplRole.Authority && !rpl.IsOwnerProxy())
			return;

		// only the server eases it back, a client takes the speed into the wall out of its prediction
		float back = 0;
		if (rpl.Role() == RplRole.Authority)
			back = Math.Min(dist / Math.Max(timeSlice, 0.001) * 0.2, HOLD_SPEED);

		float into = vector.Dot(phys.GetVelocityAt(kingpin), away);
		if (into <= -back)
			return;

		phys.SetVelocity(phys.GetVelocity() - away * (into + back));
	}

	//------------------------------------------------------------------------------------------------
	//! The weight of our semitrailer on the kingpin [kg], no more than the tractor is allowed to take.
	//! 0 unless m_bKingpinMass is on: the tractor then keeps the mass vanilla tuned it for.
	protected float KingpinMass(IEntity owner)
	{
		if (!m_bKingpinMass || m_TrailerComp.HasDrawbar())
			return 0;

		Physics phys = owner.GetPhysics();
		if (!phys || !phys.IsDynamic())
			return 0;

		float ownMass = m_fOwnMass;
		if (m_fCarriedMass == 0)
			ownMass = phys.GetMass();

		return Math.Min(m_TrailerComp.GetKingpinMass(), ownMass * m_fMaxKingpinLoad);
	}

	//------------------------------------------------------------------------------------------------
	//! Makes the tractor heavier by the weight it carries on the fifth wheel, 0 gives it its own mass
	//! back. Runs on every machine, so the driver's prediction and the server agree.
	protected void CarryMass(IEntity owner, float mass)
	{
		if (mass == m_fCarriedMass)
			return;

		// supplies go in and out a few at a time
		if (mass > 0 && Math.AbsFloat(mass - m_fCarriedMass) < MASS_STEP)
			return;

		Physics phys = owner.GetPhysics();
		if (!phys || !phys.IsDynamic())
			return;

		if (m_fCarriedMass == 0)
			m_fOwnMass = phys.GetMass();

		m_fCarriedMass = mass;
		phys.SetMass(m_fOwnMass + mass);
	}

	//------------------------------------------------------------------------------------------------
	//! Part of its pull the engine keeps: the mass the tractor moves by its own physics against the
	//! mass of the whole train
	protected float TrainPull(IEntity owner)
	{
		Physics phys = owner.GetPhysics();
		if (!phys || !phys.IsDynamic())
			return 1;

		float ownMass = m_fOwnMass;
		if (m_fCarriedMass == 0)
			ownMass = phys.GetMass();

		// what the tractor moves by its own physics: its mass and what is in its wheels
		float moved = ownMass + m_fCarriedMass + m_fWheelLoad;
		float train = ownMass + m_TrailerComp.GetTrainMass();
		if (train <= moved)
			return 1;

		float pull = 1 - m_fTrainDrag * (1 - moved / train);
		return Math.Round(pull * 100) * 0.01;
	}

	//------------------------------------------------------------------------------------------------
	//! Mass of the train that the trailers don't brake themselves [kg], in steps so the wheels are
	//! not set again for every supply that goes in
	protected float PushingMass(IEntity owner)
	{
		Physics phys = owner.GetPhysics();
		if (m_fTrainPush <= 0 || !phys || !phys.IsDynamic())
			return 0;

		float pushing = (m_TrailerComp.GetTrainMass() - m_fCarriedMass) * m_fTrainPush;
		return Math.Max(Math.Round(pushing / WHEEL_STEP) * WHEEL_STEP, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Puts that mass into the wheels of the tractor, 0 gives them their own mass back. A wheel is a
	//! disc: turning, half of its mass counts like mass of the vehicle, so each wheel gets twice its
	//! share. Runs on every machine, like CarryMass.
	protected void LoadWheels(IEntity owner, float mass)
	{
		if (mass == m_fWheelLoad)
			return;

		FindEngine(owner);
		if (!m_Engine || !m_Engine.IsValid())
			return;

		int wheels = m_Engine.WheelCount();
		if (wheels <= 0)
			return;

		m_fWheelLoad = mass;
		for (int i = 0; i < wheels; i++)
		{
			m_Engine.WheelSetMassState(i, m_Engine.WheelGetMass(i) + 2 * mass / wheels);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A shot tyre in the train drags like one on the truck. Vanilla gives a damaged wheel a rolling
	//! drag (SCR_WheelHitZone.UpdateWheelState: WheelSetRollingDrag 0.1 punctured, 1 destroyed). The
	//! trailer wheels are not in the wheel simulation, so their drag goes onto our wheels of the same
	//! side, scaled by the load: drag times the mass on the trailer wheel, shared by our wheels of that
	//! side by the mass on each of them. So the truck pulls to the side of the shot tyre and needs more
	//! power. A wheel never gets more than a destroyed one has (1). Our own damage stays: vanilla sets
	//! the drag again when a wheel of ours changes its state, that becomes the base then.
	//! left / right: [kg] from SST_SemiTrailerComponent.GetTrainTyreDrag. Runs on every machine, like LoadWheels.
	protected void SetTyreDrag(IEntity owner, float left, float right)
	{
		if (!m_bTyreDrag && left <= 0 && right <= 0)
			return;

		FindEngine(owner);
		if (!m_Engine || !m_Engine.IsValid())
			return;

		int wheels = m_Engine.WheelCount();
		Physics phys = owner.GetPhysics();
		if (wheels <= 0 || !phys)
			return;

		if (m_aDragBase.Count() != wheels)
		{
			m_aDragBase.Clear();
			m_aDragSet.Clear();
			for (int i = 0; i < wheels; i++)
			{
				float drag = m_Engine.WheelGetRollingDrag(i);
				m_aDragBase.Insert(drag);
				m_aDragSet.Insert(drag);
			}
		}

		// mass on each of our wheels and how many there are on each side
		float wheelMass = phys.GetMass() / wheels;
		int leftWheels = 0;
		for (int i = 0; i < wheels; i++)
		{
			if (m_Engine.WheelGetPosition(i)[0] < 0)
				leftWheels++;
		}

		int rightWheels = wheels - leftWheels;
		m_bTyreDrag = left > 0 || right > 0;
		for (int i = 0; i < wheels; i++)
		{
			float current = m_Engine.WheelGetRollingDrag(i);
			if (!float.AlmostEqual(current, m_aDragSet[i]))
				m_aDragBase[i] = current;

			float extra = 0;
			if (wheelMass > 0)
			{
				if (m_Engine.WheelGetPosition(i)[0] < 0)
				{
					if (leftWheels > 0)
						extra = left / (leftWheels * wheelMass);
				}
				else if (rightWheels > 0)
				{
					extra = right / (rightWheels * wheelMass);
				}
			}

			float drag = m_aDragBase[i];
			if (extra > 0)
				drag = Math.Max(drag, Math.Min(drag + extra, 1));

			m_aDragSet[i] = drag;
			if (!float.AlmostEqual(current, drag))
				m_Engine.WheelSetRollingDrag(i, drag);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void FindEngine(IEntity owner)
	{
		if (m_bEngineChecked)
			return;

		m_bEngineChecked = true;
		m_Engine = VehicleWheeledSimulation.Cast(owner.FindComponent(VehicleWheeledSimulation));
		m_EngineDamage = SCR_VehicleDamageManagerComponent.Cast(owner.FindComponent(SCR_VehicleDamageManagerComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! Lowers peak torque and power of the engine like vanilla does for engine damage
	//! (SCR_VehicleDamageManagerComponent.SetEngineEfficiency), on top of that damage. Vanilla writes
	//! the two again when the damage changes, so this looks at them every frame while a train is on.
	protected void SetPull(IEntity owner, float pull)
	{
		if (pull == 1 && m_fPull == 1)
			return;

		FindEngine(owner);
		m_fPull = pull;
		if (!m_Engine || !m_Engine.IsValid())
			return;

		float efficiency = pull;
		if (m_EngineDamage)
			efficiency *= m_EngineDamage.GetEngineEfficiency();

		float torque = efficiency * m_Engine.EngineGetPeakTorque();
		if (Math.AbsFloat(m_Engine.EngineGetPeakTorqueState() - torque) < 0.5)
			return;

		m_Engine.EngineSetPeakTorqueState(torque);
		m_Engine.EngineSetPeakPowerState(efficiency * m_Engine.EngineGetPeakPower());
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsTipped(IEntity owner, float timeSlice)
	{
		vector up = owner.GetTransformAxis(1);
		if (up[1] >= TIPPED_UP)
		{
			m_fTippedTime = 0;
			return false;
		}

		m_fTippedTime += timeSlice;
		return m_fTippedTime >= TIPPED_TIME;
	}

	//------------------------------------------------------------------------------------------------
	protected void Step(IEntity tractor, IEntity trailer, float dt, bool firstStep)
	{
		int wheelCount = m_TrailerComp.GetWheelCount();
		if (wheelCount == 0)
			return;

		float length = m_TrailerComp.GetKingpinToBogie();
		float axleOffset = m_TrailerComp.GetAxleY();
		float radius = m_TrailerComp.GetWheelRadius();
		float rest = m_TrailerComp.GetRestCompression();
		float travel = m_TrailerComp.GetTravel();
		float mass = m_fTrailerMass;

		vector kingpin = tractor.CoordToParent(m_vCouple);
		vector tractorFwd = tractor.GetTransformAxis(2);
		tractorFwd[1] = 0;
		if (tractorFwd.LengthSq() < 0.0001)
			return;

		tractorFwd.Normalize();

		if (!m_bHasState)
			InitState(tractor, trailer, kingpin, tractorFwd, length, radius, wheelCount);
		else if (vector.DistanceXZ(kingpin, m_vLastKingpin) > m_fTeleportDist)
			ResetState(tractor, kingpin, tractorFwd, length, radius, wheelCount);

		m_vLastKingpin = kingpin;

		m_vKingOffset = m_vKingOffset * (1 - Math.Clamp(dt * 4, 0, 1));
		kingpin = kingpin + m_vKingOffset;

		// bogie trails the kingpin
		vector heading = kingpin - m_vBogie;
		heading[1] = 0;
		if (heading.LengthSq() < 0.0001)
			heading = tractorFwd;

		heading.Normalize();

		float maxArt = m_fMaxArticulation * Math.DEG2RAD;
		float art = SignedAngle(tractorFwd, heading);
		if (art > maxArt || art < -maxArt)
			heading = RotateY(tractorFwd, Math.Clamp(art, -maxArt, maxArt));

		m_vHeading = heading;
		m_vBogie = kingpin - heading * length;
		vector right = Vector(heading[2], 0, -heading[0]);

		float restAngle = Math.Atan2(-axleOffset, length);
		m_fPitch = Math.Atan2(kingpin[1] - m_fAxleY, length) - restAngle;

		// How the fifth wheel plate slopes along the trailer and across it. With the trailer at an
		// angle to the tractor, the tractor's pitch is partly roll for the trailer and the other way
		// round, so its own pitch and roll are no use here.
		vector plateUp = tractor.GetTransformAxis(1);
		float tractorPitch = Math.Atan2(-vector.Dot(plateUp, heading), plateUp[1]);
		float tractorRoll = Math.Atan2(-vector.Dot(plateUp, right), plateUp[1]);

		// wheels
		// The springs carry the trailer at its static compression: at rest height when empty, deeper
		// with a load on it. A heavier trailer sits lower and swings slower.
		float bogieMass = mass * m_TrailerComp.GetAxleShare();
		float spring = bogieMass * GRAVITY / (wheelCount * Math.Max(m_fStaticCompression, 0.01));
		float damping = m_TrailerComp.GetDamping();
		float damper = 2 * damping * Math.Sqrt(spring * bogieMass / wheelCount);
		float sinPitch = Math.Sin(m_fPitch);
		float sinRoll = Math.Sin(m_fRoll);

		// The ground is traced once per frame. On a slope it is lower (or higher) than in the frame
		// before, and the sub steps go from the old height to the new one evenly. With the new height
		// in all of them the axle seems to fall towards ground that stands still, the dampers push
		// back and throw the bogie up: the trailer jumped all the way down a hill.
		bool traceWheels = firstStep || m_aWheelGround.Count() != wheelCount;
		if (m_aWheelGround.Count() != wheelCount)
		{
			m_aWheelGround.Clear();
			m_aWheelGroundLast.Clear();
			for (int i = 0; i < wheelCount; i++)
			{
				m_aWheelGround.Insert(NO_GROUND);
				m_aWheelGroundLast.Insert(NO_GROUND);
			}
		}

		float force = 0;
		float torque = 0;
		float halfTrack = 0;
		float maxComp = -1;
		for (int i = 0; i < wheelCount; i++)
		{
			vector local = m_TrailerComp.GetWheelLocal(i);
			float along = local[2] + length;
			float side = local[0];
			halfTrack = Math.Max(halfTrack, Math.AbsFloat(side));

			vector pos = m_vBogie + heading * along + right * side;
			float axleY = m_fAxleY + along * sinPitch + side * sinRoll;
			if (traceWheels)
			{
				float traced = GroundY(tractor, trailer, pos, axleY);

				// Higher than the middle of the wheel: that is a wall, a rock or a hay bale the wheel
				// got into, nothing it could roll onto. The wheel stays on the ground it had.
				float before = m_aWheelGround[i];
				float wheelCentre = axleY - rest + Math.Clamp(m_aComp[i], 0, travel);
				if (before > NO_GROUND && traced > wheelCentre && traced - before > GROUND_EDGE)
					traced = before;

				m_aWheelGroundLast[i] = m_aWheelGround[i];
				m_aWheelGround[i] = traced;
			}

			float ground = m_aWheelGround[i];
			float groundLast = m_aWheelGroundLast[i];
			if (ground > NO_GROUND && groundLast > NO_GROUND && Math.AbsFloat(ground - groundLast) < GROUND_EDGE)
				ground = groundLast + (ground - groundLast) * m_fFrameDone;

			float comp = -1;
			if (ground > NO_GROUND)
				comp = ground + m_TrailerComp.GetWheelRadiusAt(i) - (axleY - rest);

			float wheelForce = 0;
			if (comp > 0)
			{
				float clamped = Math.Min(comp, travel);

				// no damping on the first contact, a stone would launch the trailer otherwise
				float rate = 0;
				if (m_aComp[i] > 0)
					rate = Math.Clamp((clamped - Math.Min(m_aComp[i], travel)) / dt, -4, 4);

				wheelForce = spring * clamped + damper * rate;
				if (comp > travel)
					wheelForce += spring * 6 * (comp - travel); // bump stop

				wheelForce = Math.Max(wheelForce, 0);
			}

			m_aComp[i] = comp;
			maxComp = Math.Max(maxComp, comp);
			force += wheelForce;
			torque += wheelForce * side;
		}

		// body points that hit the ground
		vector up = Vector(0, 1, 0);
		vector fwdP = heading * Math.Cos(m_fPitch) + up * Math.Sin(m_fPitch);
		fwdP.Normalize();
		vector rightP = up * fwdP;
		rightP.Normalize();
		vector upP = fwdP * rightP;

		float cosRoll = Math.Cos(m_fRoll);
		vector rightR = rightP * cosRoll + upP * sinRoll;
		vector upR = upP * cosRoll - rightP * sinRoll;

		int pointCount = m_TrailerComp.GetContactCount();
		if (m_aPointGround.Count() != pointCount)
		{
			m_aPointGround.Clear();
			m_aPointPen.Clear();
			for (int i = 0; i < pointCount; i++)
			{
				m_aPointGround.Insert(NO_GROUND);
				m_aPointPen.Insert(0);
			}
		}

		float contactSpring = bogieMass * GRAVITY / 0.03;
		float contactDamper = 1.4 * Math.Sqrt(contactSpring * bogieMass);
		bool contact = false;
		for (int i = 0; i < pointCount; i++)
		{
			vector local = m_TrailerComp.GetContactLocal(i);
			vector pos = kingpin + rightR * local[0] + upR * local[1] + fwdP * local[2];

			// one ground check per frame is enough here
			if (firstStep)
				m_aPointGround[i] = GroundY(tractor, trailer, pos, pos[1]);

			float pen = m_aPointGround[i] - pos[1];
			float penPrev = m_aPointPen[i];

			// A point that is deep under something all at once went into a wall or under a roof.
			// That is not ground: it does not lift the trailer until the point is out of it again.
			if (pen > 0 && (penPrev == IN_OBSTACLE || (penPrev <= 0 && pen > GROUND_EDGE)))
			{
				m_aPointPen[i] = IN_OBSTACLE;
				continue;
			}

			m_aPointPen[i] = pen;
			if (pen <= 0)
				continue;

			contact = true;

			float rate = 0;
			if (penPrev > 0)
				rate = Math.Clamp((pen - penPrev) / dt, -4, 4);

			float pointForce = contactSpring * pen + contactDamper * rate;
			if (pointForce <= 0)
				continue;

			// a point near the kingpin hardly lifts the bogie end
			force += pointForce * Math.Clamp(-local[2] / length, 0, 1.3);
			torque += pointForce * vector.Dot(pos - kingpin, right);
		}

		m_fAxleVel += (force / bogieMass - GRAVITY) * dt;
		m_fAxleY += m_fAxleVel * dt;

		// got stuck in the ground or something went wrong: back onto the ground, where the bogie is
		if (maxComp > 1 || Math.AbsFloat(m_fAxleVel) > 25 || Math.AbsFloat(m_fRollVel) > 20)
		{
			SettleAxle(radius);
			return;
		}

		// Pitch limit of the fifth wheel: a bogie that hangs in the air does not drop further than
		// the plate lets it. Wheels on the ground stay where the ground is. Forcing the limit there
		// pushed the bogie into a bank or lifted it off the ground whenever the tractor went through
		// a ditch at another angle than the trailer.
		float maxPitch = m_fMaxPitch * Math.DEG2RAD;
		float pitch = Math.Atan2(kingpin[1] - m_fAxleY, length) - restAngle;
		if (maxComp <= 0 && pitch - tractorPitch > maxPitch && m_fAxleVel < 0)
			m_fAxleVel = 0;

		if (halfTrack < 0.1)
			return;

		// roll, the fifth wheel pulls it back to the tractor's roll
		float inertia = bogieMass * halfTrack * halfTrack * 1.5;
		float rollSpring = mass * GRAVITY * halfTrack * 3;
		float rollDamper = 2 * damping * Math.Sqrt(rollSpring * inertia);
		torque += rollSpring * (tractorRoll - m_fRoll) - rollDamper * m_fRollVel;

		// in a curve the mass wants to go straight on and leans the trailer outwards, the more the
		// heavier and the higher the load
		torque += m_fLateral * mass * m_fLeanArm;

		m_fRollVel += torque / inertia * dt;
		m_fRoll += m_fRollVel * dt;

		float maxRoll = m_fMaxRoll * Math.DEG2RAD;
		if (contact)
			maxRoll = 40 * Math.DEG2RAD;

		float relRoll = m_fRoll - tractorRoll;
		if (relRoll > maxRoll || relRoll < -maxRoll)
		{
			m_fRoll = tractorRoll + Math.Clamp(relRoll, -maxRoll, maxRoll);
			m_fRollVel = 0;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Start from where the trailer is now (after coupling or when we became the owner)
	protected void InitState(IEntity tractor, IEntity trailer, vector kingpin, vector fwd, float length, float radius, int wheelCount)
	{
		vector origin = trailer.GetOrigin();
		vector trailerFwd = trailer.GetTransformAxis(2);
		trailerFwd[1] = 0;
		if (vector.Distance(origin, kingpin) > 3 || trailerFwd.LengthSq() < 0.0001)
		{
			ResetState(tractor, kingpin, fwd, length, radius, wheelCount);
			return;
		}

		trailerFwd.Normalize();
		m_vHeading = trailerFwd;
		m_vBogie = origin - trailerFwd * length;

		vector axle = trailer.CoordToParent(Vector(0, m_TrailerComp.GetAxleY(), -length));
		m_fAxleY = axle[1];
		m_fAxleVel = 0;

		vector axisX = trailer.GetTransformAxis(0);
		m_fRoll = Math.Asin(Math.Clamp(axisX[1], -1, 1));
		m_fRollVel = 0;

		// while driving the trailer still stands where the truck was before this frame's physics,
		// that is no offset to ease out
		m_vKingOffset = vector.Zero;
		if (GetSpeed() < 1)
			m_vKingOffset = origin - kingpin;

		m_aComp.Clear();
		m_aWheelGround.Clear();
		for (int i = 0; i < wheelCount; i++)
		{
			m_aComp.Insert(m_TrailerComp.GetRestCompression());
		}

		m_bHasState = true;
		m_bFreeKnown = false;
		m_bCurveKnown = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Puts the axle on the ground under its wheels and stops it. The bogie stays where it is: lining
	//! the trailer up behind the tractor (ResetState) is for a teleport, in a narrow lane it made the
	//! trailer jump straight.
	protected void SettleAxle(float radius)
	{
		float sum = 0;
		int count = 0;
		foreach (float ground : m_aWheelGround)
		{
			if (ground <= NO_GROUND)
				continue;

			sum += ground;
			count++;
		}

		if (count > 0)
			m_fAxleY = sum / count + radius;

		m_fAxleVel = 0;
		m_fRollVel = 0;

		float rest = m_TrailerComp.GetRestCompression();
		for (int i = 0, n = m_aComp.Count(); i < n; i++)
		{
			m_aComp[i] = rest;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ResetState(IEntity tractor, vector kingpin, vector fwd, float length, float radius, int wheelCount)
	{
		m_vBogie = kingpin - fwd * length;
		m_vHeading = fwd;

		float ground = GroundY(tractor, GetTrailer(), m_vBogie, kingpin[1]);
		if (ground <= NO_GROUND)
			ground = kingpin[1] - 1.2;

		m_fAxleY = ground + radius;
		m_fAxleVel = 0;

		vector axisX = tractor.GetTransformAxis(0);
		m_fRoll = Math.Asin(Math.Clamp(axisX[1], -1, 1));
		m_fRollVel = 0;
		m_vKingOffset = vector.Zero;

		m_aComp.Clear();
		m_aWheelGround.Clear();
		for (int i = 0; i < wheelCount; i++)
		{
			m_aComp.Insert(m_TrailerComp.GetRestCompression());
		}

		m_bHasState = true;
		m_bFreeKnown = false;
		m_bCurveKnown = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyPose(IEntity tractor, IEntity trailer)
	{
		if (!m_bHasState)
			return;

		vector up = Vector(0, 1, 0);
		vector fwd = m_vHeading * Math.Cos(m_fPitch) + up * Math.Sin(m_fPitch);
		fwd.Normalize();
		vector right = up * fwd;
		right.Normalize();
		up = fwd * right;

		float c = Math.Cos(m_fRoll);
		float s = Math.Sin(m_fRoll);

		vector mat[4];
		mat[0] = right * c + up * s;
		mat[1] = up * c - right * s;
		mat[2] = fwd;
		mat[3] = tractor.CoordToParent(m_vCouple) + m_vKingOffset;
		if (trailer.GetParent() == tractor)
		{
			vector local[4];
			local[0] = tractor.VectorToLocal(mat[0]);
			local[1] = tractor.VectorToLocal(mat[1]);
			local[2] = tractor.VectorToLocal(mat[2]);
			local[3] = tractor.CoordToLocal(mat[3]);
			trailer.SetLocalTransform(local);
		}
		else
		{
			trailer.SetWorldTransform(mat);
		}

		trailer.Update();

		foreach (int i, float comp : m_aComp)
		{
			m_TrailerComp.SetSimCompression(i, comp);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float GroundY(IEntity tractor, IEntity trailer, vector pos, float nearY)
	{
		TraceParam param = new TraceParam();
		param.Start = Vector(pos[0], nearY + 1.5, pos[2]);
		param.End = Vector(pos[0], nearY - 3, pos[2]);
		param.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		param.LayerMask = EPhysicsLayerDefs.VehicleCast;

		s_TraceTractor = tractor;
		s_TraceTrailer = trailer;
		s_TraceTowed = null;
		if (m_TrailerComp)
			s_TraceTowed = m_TrailerComp.GetTowedTrailer();
		BaseWorld world = tractor.GetWorld();
		float frac = world.TraceMove(param, TraceFilter);
		if (frac >= 1)
		{
			// start may be under the surface, try again from higher up
			param.Start = Vector(pos[0], nearY + 8, pos[2]);
			frac = world.TraceMove(param, TraceFilter);
			if (frac >= 1)
				return NO_GROUND;
		}

		return param.Start[1] + (param.End[1] - param.Start[1]) * frac;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool TraceFilter(notnull IEntity e)
	{
		// the dolly (or trailer) our trailer tows sits right behind it, under its rear end
		if (IsPartOf(e, s_TraceTractor) || IsPartOf(e, s_TraceTrailer) || IsPartOf(e, s_TraceTowed))
			return false;

		return !ChimeraCharacter.Cast(e.GetRootParent());
	}

	//------------------------------------------------------------------------------------------------
	protected static float SignedAngle(vector a, vector b)
	{
		return Math.Atan2(a[2] * b[0] - a[0] * b[2], a[0] * b[0] + a[2] * b[2]);
	}

	//------------------------------------------------------------------------------------------------
	protected static vector RotateY(vector v, float angle)
	{
		float c = Math.Cos(angle);
		float s = Math.Sin(angle);
		return Vector(v[0] * c + v[2] * s, 0, v[2] * c - v[0] * s);
	}
}
