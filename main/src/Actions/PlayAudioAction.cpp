#include "PlayAudioAction.h"
#include "Services/Audio.h"
#include <ServiceLocator.h>

void PlayAudioAction::loop(){
	if(played){
		return;
	}

	Audio* audio = Services.get<Audio>(Service::Audio);
	if(audio == nullptr){
		return;
	}

	if(audio->getCurrentPlayingFile() == getFile()){
		return;
	}

	audio->play(getFile(), true);

	played = true;
}
