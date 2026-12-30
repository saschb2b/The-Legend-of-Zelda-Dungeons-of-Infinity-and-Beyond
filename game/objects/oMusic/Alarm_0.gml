Music_Stop();

if(SongPlaying_Asset == noone) exit;

NovaSongs_StartVoice();

_Music_SetGain(1.0);
State = MusicState.Playing;
