#include "days.h"
#include "variables.h"

int day = 0;
int hour = 0;
float seconds = 0;

void countDays(float dt) {
	seconds += (dt * 4);

	if (seconds >= 60.0f) {
		hour++;
		seconds = 0.0f;
	}
	if (hour > 23) {
		day++;
		hour = 0;
		sallesForDay = 0;
	}
}