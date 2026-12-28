###############################################################################
#####  LOGSAS.DLL - Swords & Sorcery for Worldgroup 2 (DOS)                ####
###############################################################################
!include $(WGDEV)\src\gcrules.mak

VIRDIR = .\GCVIRDAT

DLLLIB = $(DLLLIB) wgserver.lib galgsbl.lib
DEFILE =
PARSEOPTS = $(PARSEOPTS) -I. -DIS30 -DSASHOST

!if $(OS) == WG2
DLLLIB = $(DLLLIB) $(BORLAND)\lib\mathh.lib ${DOSEXT}\bc4\lib\phapi.lib
MATHDLL = $(DOSEXT)\bc4\lib\fpdmy
DEFILE = $(WGLIBDIR)\mathdef.def
!endif

OBJFILES = \
     ${TEMPDIR}\logsas.obj \
     ${TEMPDIR}\sastable.obj \
     ${TEMPDIR}\saschar.obj \
     ${TEMPDIR}\sastext.obj \
     ${TEMPDIR}\sascmd.obj \
     ${TEMPDIR}\sasview.obj \
     ${TEMPDIR}\saswalk.obj \
     ${TEMPDIR}\sasitem.obj \
     ${TEMPDIR}\sasfloor.obj \
     ${TEMPDIR}\sasfight.obj \
     ${TEMPDIR}\sasmagic.obj \
     ${TEMPDIR}\sasmind.obj \
     ${TEMPDIR}\sasshop.obj

start:              \
     $(GCBUILD)     \
     logsas.dll

logsas.dll:         \
     $(OBJFILES)    \
     $(DLLLIB)      \
     $(DEFILE)
     $(LINK) $(LIBCMD) @&&|
$(PRODLL) ${MATHDLL} $(OBJFILES)
$(RUNDIR)\$&
$(RUNDIR)\$&
$(DLLLIB) $(LINKDLL)
$(DEFILE)
|
