#ifndef PERSE_ROVER_RECONNECTSTATE_H
#define PERSE_ROVER_RECONNECTSTATE_H

#include "Services/StateMachine.h"

class Audio;

class ReconnectState : public State {
public:
	explicit ReconnectState();
	virtual ~ReconnectState() override;

protected:
	virtual void loop() override;

private:
	Audio* audio = nullptr;
	uint64_t startTime = 0;

	static constexpr uint32_t ReconnectTimeout = 30000; // 30 seconds total
	static constexpr uint32_t AcceptPollMs = 500;       // 500ms select timeout per attempt
};

#endif //PERSE_ROVER_RECONNECTSTATE_H
