CC=i686-w64-mingw32-gcc
CFLAGS=-O2 -Wall -Wextra -std=c11 -fno-ident
LDFLAGS=-shared -static-libgcc -Wl,--kill-at -Wl,--enable-stdcall-fixup -s
all: version.dll dsound.dll
QUELLEN=patch.c protokoll.c wege.c einstellungen.c tanker.c adressen.c
version.dll: version.def exports_version.h proxy.c patch.c protokoll.c protokoll.h kknd.h wege.c wege.h einstellungen.c einstellungen.h tanker.c tanker.h adressen.c adressen.h
	$(CC) $(CFLAGS) -DPROXY_HEADER='"exports_version.h"' -o $@ version.def proxy.c $(QUELLEN) $(LDFLAGS)
dsound.dll: dsound.def exports_dsound.h proxy.c patch.c protokoll.c protokoll.h kknd.h wege.c wege.h einstellungen.c einstellungen.h tanker.c tanker.h adressen.c adressen.h
	$(CC) $(CFLAGS) -DPROXY_HEADER='"exports_dsound.h"' -o $@ dsound.def proxy.c $(QUELLEN) $(LDFLAGS)
clean:
	rm -f version.dll dsound.dll
