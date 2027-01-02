# libSceSigninDialog

## add Silent stubs

- [sceSigninDialogOpen](../../../core/libs/prx/libSceSigninDialog/Export.cpp) offers the host PSN notice with `ANYPS5_PSN_DIALOGS=show`. [PPSA20800](https://github.com/mattias800/prosper/pull/3802) uses this dialog for PSN sign-in. The console's offline display is unmeasured.

# libScePlayerInvitationDialog

## add Silent stubs

- [scePlayerInvitationDialogOpen](../../../core/libs/prx/libScePlayerInvitationDialog/libScePlayerInvitationDialog.cpp) offers the host PSN notice with `ANYPS5_PSN_DIALOGS=show`. [SharpProspero](https://github.com/SvenGDK/SharpProspero/blob/5dfdb4b0b166e83dc9ae275001afb695f12c7174/src/SharpProspero/Interop/Dialog/PlayerInvitationDialog.cs#L80-L82) describes a signed-in player inviting friends to a Player session. The console's offline display is unmeasured.
