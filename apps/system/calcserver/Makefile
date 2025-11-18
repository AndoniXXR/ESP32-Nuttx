############################################################################
# apps/system/calcserver/Makefile
#
############################################################################

include $(APPDIR)/Make.defs

# Calculator Server built-in application info

PROGNAME  = calcserver
PRIORITY  = SCHED_PRIORITY_DEFAULT
STACKSIZE = $(CONFIG_DEFAULT_TASK_STACKSIZE)
MODULE    = y

# Calculator Server

MAINSRC = calcserver_main.c

include $(APPDIR)/Application.mk
