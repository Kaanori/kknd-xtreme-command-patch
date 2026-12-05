CC=i686-w64-mingw32-gcc
CFLAGS=-O2 -Wall -Wextra -std=c11 -fno-ident
LDFLAGS=-shared -static-libgcc -Wl,--kill-at -Wl,--enable-stdcall-fixup -s
version.dll: version.def proxy.c patch.c protokoll.c protokoll.h kknd.h wege.c wege.h einstellungen.c einstellungen.h tanker.c tanker.h adressen.c adressen.h
	$(CC) $(CFLAGS) -o $@ version.def proxy.c patch.c protokoll.c wege.c einstellungen.c tanker.c adressen.c $(LDFLAGS)
clean:
	rm -f version.dll
