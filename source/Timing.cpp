#include "Timing.h"

#include <chrono>
#include <cmath>

namespace pepper::timing
{
namespace
{
/// Frames that must agree before the host's clock unit is settled.
constexpr int kVotes = 4;

double wallSeconds()
{
	using namespace std::chrono;
	static const steady_clock::time_point start = steady_clock::now();
	return duration_cast< duration< double > >( steady_clock::now() - start ).count();
}
} // namespace

void Clock::Observe( double hostTime )
{
	raw_ = hostTime;
}

double Clock::Tick()
{
	repeated_            = false;
	const double wallNow = wallOverride_ >= 0.0 ? wallOverride_ : wallSeconds();
	if( wallStart_ < 0.0 )
		wallStart_ = wallNow;

	//A repeat: the host drawing an instant it has already drawn. The clock
	//holds, and so do the vote's last readings (Timing.h). In the host's own
	//unit until it is known: a real frame moves it by milliseconds either way.
	if( !advanceOnRepeat_ && epochSet_ && raw_ >= 0.0 && lastRaw_ >= 0.0 )
	{
		const double moved = ( raw_ - lastRaw_ ) * ( scale_ != 0.0 ? scale_ : 1.0 );
		if( moved >= 0.0 && moved < kRepeatSeconds )
		{
			if( repeatRun_ < kMaxRepeats )
			{
				++repeatRun_;
				repeated_ = true;
				return elapsed;
			}
		}
		else
			repeatRun_ = 0;
	}

	const bool voting = scale_ == 0.0;
	if( voting && raw_ >= 0.0 && lastRaw_ >= 0.0 && lastWall_ >= 0.0 )
	{
		const double hostDelta = raw_ - lastRaw_;
		const double wallDelta = wallNow - lastWall_;

		//A paused host, a looping clip or a stalled frame tells us nothing.
		if( hostDelta > 0.0 && wallDelta >= 0.0005 )
		{
			const double ratio = hostDelta / wallDelta;
			if( ratio > 0.1 && ratio < 10.0 )
				++secondsVotes_;
			else if( ratio > 100.0 && ratio < 10000.0 )
				++millisVotes_;

			if( secondsVotes_ >= kVotes || millisVotes_ >= kVotes )
				scale_ = millisVotes_ > secondsVotes_ ? 0.001 : 1.0;
		}
	}

	if( raw_ >= 0.0 )
		lastRaw_ = raw_;
	lastWall_ = wallNow;

	//Until the unit is settled -- and for a host that never calls SetTime --
	//run on the real clock: wrong in origin but right in rate.
	const double wallElapsed = wallNow - wallStart_;
	const double seconds     = ( raw_ >= 0.0 && scale_ != 0.0 ) ? raw_ * scale_ : wallElapsed;

	//The epoch. Everything downstream is a difference, so the absolute value
	//of the host's clock never reaches the arithmetic -- see Timing.h.
	if( !epochSet_ )
	{
		epoch_    = seconds;
		epochSet_ = true;
	}
	else if( voting && scale_ != 0.0 && !crossClock_ )
	{
		//The hand-over: the epoch was a wall reading, and from here the
		//seconds are the host's. Moving it by the difference of the two
		//origins makes this frame's step the wall's own (Timing.h).
		epoch_ += seconds - wallElapsed;
	}

	elapsed = seconds - epoch_;
	return elapsed;
}

} // namespace pepper::timing
