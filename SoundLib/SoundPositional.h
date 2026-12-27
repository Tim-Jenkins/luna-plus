// How loud a positioned sound effect is, and where it sits between the speakers (#86).
//
// Miles' software provider, which the client asked for ("Miles Fast 2D Positional Audio",
// Init's bForceSoftware), placed a sound by volume and pan alone. This does the same from the
// sound's position relative to the listener, in the game's left-handed coordinates: x to the
// right, y up, z ahead (SoundLib.h). Plain functions, so soundlib_test can check them.
#pragma once

#include <math.h>

// The gain for a sound at this distance: full up to the minimum distance, then falling as
// minimum / distance, and silent beyond the maximum distance.
inline float SoundDistanceGain(float distance, float minDistance, float maxDistance)
{
	if (distance <= minDistance || distance <= 0.0f)
		return 1.0f;
	if (distance > maxDistance)
		return 0.0f;
	return minDistance / distance;
}

// The pan for a sound at this position relative to the listener: -1 left, 0 centre, 1 right.
// A sound within the minimum distance moves towards the centre, so one passing through the
// listener doesn't jump from one side to the other.
inline float SoundPan(float x, float y, float z, float minDistance)
{
	float distance = sqrtf(x * x + y * y + z * z);
	if (distance < minDistance)
		distance = minDistance;
	if (distance <= 0.0f)
		return 0.0f;
	const float pan = x / distance;
	return pan < -1.0f ? -1.0f : (pan > 1.0f ? 1.0f : pan);
}

inline float SoundDistance(float x, float y, float z)
{
	return sqrtf(x * x + y * y + z * z);
}
