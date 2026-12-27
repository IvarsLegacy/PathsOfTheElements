Scriptname PF_MCM extends MCM_ConfigBase
{Paths of the Elements - the MCM Helper page (Data\MCM\Config\Pfade\config.json). MCM Helper stores the values in
Data\MCM\Settings\Pfade.ini; this script only tells Pfade.dll to read them again. GPL-3.0-or-later.}

Event OnSettingChange(string a_ID)
	SendModEvent("Pfade_SettingsChanged")
EndEvent

Event OnConfigClose()
	SendModEvent("Pfade_SettingsChanged")
EndEvent
