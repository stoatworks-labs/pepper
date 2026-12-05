#pragma once

/**
    The host's clock, and the one thing Pepper takes from it: real elapsed
    time, in seconds, in double, frame-relative.

    Only the foil's ripple moves with time -- a tensioned membrane ringing in
    its modes -- so the ghost's wobble has to run at real hertz, not per
    frame, and it has to survive the two clock lessons the fleet has already
    paid for. Copied from relay, unchanged but for the namespace:

    - **Resolume hands over milliseconds, not seconds.** The FFGL header never
      says which, and hosts disagree. `Clock` settles the unit by watching the
      host's clock against a real one for a few frames -- the ratio names the
      unit -- exactly as tinsel, genlock, wipe and relay do. Measured on genlock
      and wipe in Arena 7.27.1: a MIXER gets SetTime every frame, in
      milliseconds.
    - **A float cannot hold the host's clock.** Resolume counts milliseconds
      from the start of the session, and past about 4.99e8 ms a 32-bit float
      can no longer represent consecutive milliseconds. So the first settled
      reading becomes the epoch, everything downstream is `now - epoch` in
      double, and what the shader is handed is never a time at all: each
      ripple mode's phase is reduced in double on the CPU and only its cosine
      reaches the GPU.
*/
namespace pepper::timing
{

/// The host's clock, in seconds, with its unit worked out by observation.
class Clock
{
public:
	/// Called from the plugin's SetTime with whatever the host said.
	void Observe( double hostTime );

	/// Advance to this frame. Must be called once per ProcessOpenGL, after
	/// Observe. Returns seconds since the epoch.
	///
	/// **A repeat draw does not advance.** Resolume draws each instant two
	/// or more times (the preview, the output, the thumbnails) with SetTime
	/// repeating the same time. A draw whose host time moved by less than
	/// kRepeatSeconds (and not backwards) returns the last result, and the
	/// vote's readings stay where the instant's first draw left them, for up
	/// to kMaxRepeats in a row; more than that is a host clock that has
	/// stopped, and every call counts again. Without it, until the unit was
	/// settled the clock ran on the wall BETWEEN the draws of one instant,
	/// so the preview's foil and the output's disagreed.
	///
	/// **The hand-over keeps the step.** Until the unit is settled the clock
	/// runs on the wall; the frame it settles, the epoch moves by the
	/// difference of the two clocks' origins, so that frame steps by the
	/// wall's own step. It used to step ACROSS the two (Resolume's ~1e5 s
	/// against a few wall frames), and the foil's ripple jumped once.
	double Tick();

	/// True when the last Tick was a repeat draw of an instant already drawn.
	bool Repeated() const
	{
		return repeated_;
	}

	static constexpr double kRepeatSeconds = 0.0005;
	static constexpr int kMaxRepeats       = 8;

	/// Seconds since the epoch, as of the last Tick.
	double Elapsed() const
	{
		return elapsed;
	}

	/// The multiplier taking the host's unit to seconds: 1.0 for seconds,
	/// 0.001 for milliseconds, 0 while undecided. Declared rather than
	/// inferred by the offline harness, which knows what it sends.
	void SetScaleForTest( double scale )
	{
		scale_ = scale;
	}

	double Scale() const
	{
		return scale_;
	}

	/// The wall clock's reading, in seconds, for a harness that sends time
	/// as Resolume does (the vote measures the host's steps against the
	/// wall's). Negative reads the steady clock again.
	void SetWallForTest( double seconds )
	{
		wallOverride_ = seconds;
	}

	/// The negative controls (pepper::Fault): every draw a step, and the
	/// hand-over taken across the two clocks.
	void SetFaultsForTest( bool advanceOnRepeat, bool crossClock )
	{
		advanceOnRepeat_ = advanceOnRepeat;
		crossClock_      = crossClock;
	}

	bool Observed() const
	{
		return raw_ >= 0.0;
	}

	double Raw() const
	{
		return raw_;
	}

	void Votes( int& seconds, int& millis ) const
	{
		seconds = secondsVotes_;
		millis  = millisVotes_;
	}

private:
	double raw_        = -1.0;///< the host's last reading, in the host's unit
	double lastRaw_    = -1.0;
	double lastWall_   = -1.0;
	double wallStart_  = -1.0;
	double scale_      = 0.0;
	double epoch_      = 0.0;
	bool epochSet_     = false;
	int secondsVotes_  = 0;
	int millisVotes_   = 0;
	double elapsed     = 0.0;
	double wallOverride_ = -1.0;
	int repeatRun_       = 0;
	bool repeated_       = false;
	bool advanceOnRepeat_ = false;
	bool crossClock_      = false;
};

} // namespace pepper::timing
