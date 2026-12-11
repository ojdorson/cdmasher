// ctdbrepair: standalone test of CUETools DB (CTDB) repair. MIT licence.
//
// Scheme (from CUETools.Parity / CUETools.AccurateRip, github.com/gchudov/cuetools.net):
// Reed-Solomon over GF(2^16), polynomial 0x1100B. Every 16-bit half-sample of the disc audio
// is a symbol. Symbol number j of the disc (counted from the first sample of track 1) belongs
// to "part" j % stride (stride is 11760 SHORTS = the entry's stride="5880" stereo samples); strides 1..stridecount (stride 0 and the tail are lead-in/out, not
// covered) form one codeword per part. The server file holds, per part, `npar` syndromes
//   S_i = Horner over the part's symbols: s = d ^ s * alpha^i   (i = 0..npar-1)
// stored i-major: file[ j + i * stride ]  (stride in shorts) (little-endian 16 bit).
// Differences between the syndromes of our audio and the file's are the syndromes of the
// error pattern; Berlekamp-Massey, Chien search and Forney (first root alpha^0) fix it.
//
//   ctdbrepair check   audio.raw parity.bin [--npar 8] [--stride 11760] [--layout i|j]
//   ctdbrepair repair  audio.raw parity.bin fixed.raw [...]
//   ctdbrepair selftest
// audio.raw: 16-bit little-endian stereo PCM of exactly the disc's audio (track 1 start to
// lead-out), already corrected for the drive offset.

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

typedef uint16_t u16;

static u16 gExp[131070];
static u16 gLog[65536];

static void
InitField()
{
	uint32_t d = 1;
	for (int i = 0; i < 65535; i++) {
		gExp[i] = gExp[65535 + i] = (u16)d;
		gLog[d] = (u16)i;
		d <<= 1;
		if (d & 0x10000)
			d = (d ^ 0x1100B) & 0xffff;
	}
}

static inline u16 Mul(u16 a, u16 b) { return a && b ? gExp[gLog[a] + gLog[b]] : 0; }
static inline u16 MulExp(u16 a, int e) { return a ? gExp[gLog[a] + (e % 65535 + 65535) % 65535] : 0; }
static inline u16 Div(u16 a, u16 b) { return a ? gExp[gLog[a] + 65535 - gLog[b]] : 0; }


struct Layout {
	int stride = 11760;		// in 16-bit values; the CTDB entry says 5880 (stereo samples)
	int npar = 8;
	long shorts = 0;		// shorts in the audio
	long strides = 0;		// strides in the codewords (1..strides)
};


static void
Setup(Layout& l, long samples)
{
	l.shorts = samples * 2;
	l.strides = l.shorts / l.stride - 2;
}


// syndromes of the audio, [part * npar + i]
static std::vector<u16>
Syndromes(const Layout& l, const int16_t* audio)
{
	std::vector<u16> syn((size_t)l.stride * l.npar, 0);
	for (long k = 1; k <= l.strides; k++) {
		const u16* row = (const u16*)audio + k * l.stride;
		for (int p = 0; p < l.stride; p++) {
			u16 d = row[p];
			u16* s = &syn[(size_t)p * l.npar];
			s[0] ^= d;
			for (int i = 1; i < l.npar; i++)
				s[i] = d ^ MulExp(s[i], i);
		}
	}
	return syn;
}


// reads the server file into [part * npar + i] using one of the two layouts
static bool
ReadServer(const char* path, const Layout& l, bool iMajor, std::vector<u16>& out, int fileNpar = 0)
{
	FILE* f = fopen(path, "rb");
	if (f == NULL)
		return false;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	std::vector<u16> raw(size / 2);
	size_t got = fread(raw.data(), 2, raw.size(), f);
	fclose(f);
	if (got != raw.size())
		return false;
	if (fileNpar == 0)
		fileNpar = (int)(raw.size() / l.stride);
	out.assign((size_t)l.stride * l.npar, 0);
	for (int p = 0; p < l.stride; p++) {
		for (int i = 0; i < l.npar; i++) {
			size_t at = iMajor ? (size_t)p + (size_t)i * l.stride
				: (size_t)p * fileNpar + i;
			if (at >= raw.size())
				return false;
			out[(size_t)p * l.npar + i] = raw[at];
		}
	}
	return true;
}


struct Fix {
	long index;		// short index in the audio
	u16 xorWith;
};


// Returns number of errors (>0), 0 if none, -1 if beyond repair.
static int
DecodePart(const Layout& l, int part, const u16* E, std::vector<Fix>& fixes)
{
	const int n = l.npar;
	bool any = false;
	for (int i = 0; i < n; i++)
		any |= E[i] != 0;
	if (!any)
		return 0;

	// Berlekamp-Massey
	std::vector<u16> C(n + 1, 0), B(n + 1, 0), T;
	C[0] = B[0] = 1;
	int L = 0, m = 1;
	u16 b = 1;
	for (int i = 0; i < n; i++) {
		u16 d = E[i];
		for (int j = 1; j <= L; j++)
			d ^= Mul(C[j], E[i - j]);
		if (d == 0) {
			m++;
			continue;
		}
		T = C;
		u16 q = Div(d, b);
		for (int j = 0; j + m <= n; j++)
			C[j + m] ^= Mul(q, B[j]);
		if (2 * L <= i) {
			L = i + 1 - L;
			B = T;
			b = d;
			m = 1;
		} else
			m++;
	}
	if (L == 0 || L > n / 2)
		return -1;

	// Omega = S * C mod x^n
	std::vector<u16> omega(n, 0);
	for (int i = 0; i < n; i++)
		for (int j = 0; j <= i && j <= L; j++)
			omega[i] ^= Mul(C[j], E[i - j]);

	// Chien: position k (stride index 1..strides) has locator X = alpha^(strides - k)
	std::vector<Fix> found;
	for (long k = 1; k <= l.strides; k++) {
		int e = (int)(l.strides - k);		// X = alpha^e, X^-1 = alpha^-e
		int inv = (65535 - e % 65535) % 65535;
		u16 lam = 0;
		for (int j = 0; j <= L; j++)
			lam ^= MulExp(C[j], (int)((long)inv * j % 65535));
		if (lam != 0)
			continue;
		u16 om = 0;
		for (int j = 0; j < n; j++)
			om ^= MulExp(omega[j], (int)((long)inv * j % 65535));
		u16 der = 0;
		for (int j = 1; j <= L; j += 2)
			der ^= MulExp(C[j], (int)((long)inv * (j - 1) % 65535));
		if (der == 0)
			return -1;
		u16 mag = Mul(MulExp(1, e), Div(om, der));
		found.push_back({ k * l.stride + part, mag });
		if ((int)found.size() > L)
			return -1;
	}
	if ((int)found.size() != L)
		return -1;
	fixes.insert(fixes.end(), found.begin(), found.end());
	return L;
}


struct Result {
	int partsBad = 0;
	int partsUnfixable = 0;
	long symbols = 0;
	std::vector<Fix> fixes;
};


static Result
Compare(const Layout& l, const std::vector<u16>& ours, const std::vector<u16>& server)
{
	Result r;
	std::vector<u16> E(l.npar);
	for (int p = 0; p < l.stride; p++) {
		for (int i = 0; i < l.npar; i++)
			E[i] = ours[(size_t)p * l.npar + i] ^ server[(size_t)p * l.npar + i];
		int n = DecodePart(l, p, E.data(), r.fixes);
		if (n != 0)
			r.partsBad++;
		if (n < 0)
			r.partsUnfixable++;
		else
			r.symbols += n;
	}
	return r;
}


static void
Report(const Layout& l, const Result& r)
{
	printf("parts with differences: %d of %d, unfixable: %d, symbols to fix: %ld\n",
		r.partsBad, l.stride, r.partsUnfixable, r.symbols);
	// affected sectors (1 sector = 588 samples = 1176 shorts)
	std::vector<long> sectors;
	for (const Fix& f : r.fixes)
		sectors.push_back(f.index / 1176);
	std::sort(sectors.begin(), sectors.end());
	sectors.erase(std::unique(sectors.begin(), sectors.end()), sectors.end());
	printf("affected sectors: %zu", sectors.size());
	for (size_t i = 0; i < sectors.size() && i < 12; i++)
		printf("%s%ld", i == 0 ? " (" : ", ", sectors[i]);
	if (!sectors.empty())
		printf("%s", sectors.size() > 12 ? ", ...)" : ")");
	printf("\n");
}


static std::vector<int16_t>
LoadAudio(const char* path)
{
	std::vector<int16_t> a;
	FILE* f = fopen(path, "rb");
	if (f == NULL)
		return a;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	a.resize(size / 2);
	if (fread(a.data(), 2, a.size(), f) != a.size())
		a.clear();
	fclose(f);
	return a;
}


static int
SelfTest()
{
	// 3 minutes of noisy "audio"
	const long samples = 588L * 13500;
	Layout l;
	Setup(l, samples);
	std::vector<int16_t> audio(samples * 2);
	uint32_t seed = 12345;
	for (auto& s : audio) {
		seed = seed * 1664525u + 1013904223u;
		s = (int16_t)(seed >> 16);
	}
	std::vector<u16> server = Syndromes(l, audio.data());
	int failures = 0;

	struct Case { const char* name; int sectors; int rowsSpan; };
	// damage: n whole sectors in separate strides, repair must work up to 4 strides
	for (int damagedStrides = 0; damagedStrides <= 5; damagedStrides++) {
		std::vector<int16_t> bad = audio;
		for (int s = 0; s < damagedStrides; s++) {
			long sector = 1000 + s * 30 + 3;		// 30 sectors apart = different strides
			for (long j = 0; j < 1176; j++)
				bad[sector * 1176 + j] ^= (int16_t)(0x1234 + j * 7);
		}
		std::vector<u16> ours = Syndromes(l, bad.data());
		Result r = Compare(l, ours, server);
		for (const Fix& f : r.fixes)
			((u16*)bad.data())[f.index] ^= f.xorWith;
		bool same = bad == audio;
		bool expected = damagedStrides <= 4;
		printf("damaged sectors in %d strides: fixes %zu, unfixable parts %d, restored %s -> %s\n",
			damagedStrides, r.fixes.size(), r.partsUnfixable, same ? "yes" : "no",
			same == expected ? "ok" : "WRONG");
		if (same != expected)
			failures++;
	}
	// single bad samples scattered
	{
		std::vector<int16_t> bad = audio;
		for (int s = 0; s < 4; s++)
			bad[12000 + s * l.stride * 3] ^= 0x4000;
		std::vector<u16> ours = Syndromes(l, bad.data());
		Result r = Compare(l, ours, server);
		for (const Fix& f : r.fixes)
			((u16*)bad.data())[f.index] ^= f.xorWith;
		printf("4 scattered symbols in one part: %s\n", bad == audio ? "ok" : "WRONG");
		if (bad != audio)
			failures++;
	}
	printf(failures == 0 ? "SELFTEST PASS\n" : "SELFTEST FAIL\n");
	return failures == 0 ? 0 : 1;
}


int
main(int argc, char** argv)
{
	InitField();
	if (argc >= 2 && strcmp(argv[1], "selftest") == 0)
		return SelfTest();
	if (argc < 4 || (strcmp(argv[1], "check") != 0 && strcmp(argv[1], "repair") != 0)) {
		fprintf(stderr, "usage: %s check|repair audio.raw parity.bin [fixed.raw] "
			"[--npar N] [--stride N] [--layout i|j] [--skip samples]\n       %s selftest\n",
			argv[0], argv[0]);
		return 2;
	}
	bool repair = strcmp(argv[1], "repair") == 0;
	const char* outPath = repair && argc >= 5 ? argv[4] : NULL;
	Layout l;
	bool iMajor = true;
	long skip = 0;
	for (int i = 4; i < argc; i++) {
		if (strcmp(argv[i], "--npar") == 0 && i + 1 < argc)
			l.npar = atoi(argv[++i]);
		else if (strcmp(argv[i], "--stride") == 0 && i + 1 < argc)
			l.stride = atoi(argv[++i]);
		else if (strcmp(argv[i], "--layout") == 0 && i + 1 < argc)
			iMajor = argv[++i][0] != 'j';
		else if (strcmp(argv[i], "--skip") == 0 && i + 1 < argc)
			skip = atol(argv[++i]);
	}
	std::vector<int16_t> audio = LoadAudio(argv[2]);
	if (audio.empty()) {
		fprintf(stderr, "can't read %s\n", argv[2]);
		return 1;
	}
	if (skip > 0)
		audio.erase(audio.begin(), audio.begin() + skip * 2);
	Setup(l, (long)(audio.size() / 2));
	printf("audio: %ld samples, stride %d, strides %ld, npar %d\n", (long)(audio.size() / 2),
		l.stride, l.strides, l.npar);
	std::vector<u16> server;
	if (!ReadServer(argv[3], l, iMajor, server)) {
		fprintf(stderr, "can't read the parity file\n");
		return 1;
	}
	std::vector<u16> ours = Syndromes(l, audio.data());
	printf("part 0, ours:   ");
	for (int i = 0; i < l.npar; i++)
		printf("%04x ", ours[i]);
	printf("\npart 0, server: ");
	for (int i = 0; i < l.npar; i++)
		printf("%04x ", server[i]);
	printf("\n");
	Result r = Compare(l, ours, server);
	Report(l, r);
	if (r.partsBad == 0)
		printf("RESULT: identical (nothing to repair)\n");
	else if (r.partsUnfixable == 0)
		printf("RESULT: repairable\n");
	else
		printf("RESULT: not repairable with these parity data\n");
	if (repair && outPath != NULL && r.partsUnfixable == 0) {
		for (const Fix& f : r.fixes)
			((u16*)audio.data())[f.index] ^= f.xorWith;
		FILE* f = fopen(outPath, "wb");
		if (f == NULL || fwrite(audio.data(), 2, audio.size(), f) != audio.size()) {
			fprintf(stderr, "can't write %s\n", outPath);
			return 1;
		}
		fclose(f);
		printf("wrote %s\n", outPath);
	}
	return 0;
}
