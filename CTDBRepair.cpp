#include "CTDBRepair.h"

#include <string.h>

#include <algorithm>


namespace {

uint16 sExp[131070];
uint16 sLog[65536];
bool sReady = false;

void
InitField()
{
	if (sReady)
		return;
	uint32 d = 1;
	for (int i = 0; i < 65535; i++) {
		sExp[i] = sExp[65535 + i] = (uint16)d;
		sLog[d] = (uint16)i;
		d <<= 1;
		if (d & 0x10000)
			d = (d ^ 0x1100B) & 0xffff;
	}
	sReady = true;
}

inline uint16 Mul(uint16 a, uint16 b) { return a && b ? sExp[sLog[a] + sLog[b]] : 0; }
inline uint16 MulExp(uint16 a, int64 e) { return a ? sExp[sLog[a] + (int)(e % 65535)] : 0; }
inline uint16 Div(uint16 a, uint16 b) { return a ? sExp[sLog[a] + 65535 - sLog[b]] : 0; }

}	// namespace


RepairEngine::RepairEngine(int64 totalSamples, int32 stride, int32 npar)
	:
	fStride(stride),
	fNpar(npar),
	fStrides(0)
{
	InitField();
	if (stride < 2 || npar < 2 || npar > 16 || totalSamples < 1)
		return;
	fStrides = (totalSamples * 2) / stride - 2;
	if (fStrides < 1 || fStrides + npar > 65535) {
		fStrides = 0;
		return;
	}
	fSyndromes.assign((size_t)stride * npar, 0);
}


void
RepairEngine::AddSamples(int64 startSample, const int16* samples, int64 sampleCount)
{
	if (!Valid())
		return;
	const uint16* data = (const uint16*)samples;
	const int64 first = startSample * 2;
	const int64 count = sampleCount * 2;
	for (int64 t = 0; t < count; t++) {
		const int64 j = first + t;
		const int64 k = j / fStride;
		if (k < 1 || k > fStrides)
			continue;
		const uint16 d = data[t];
		if (d == 0)
			continue;
		const uint32 weight = (uint32)(fStrides - k);	// alpha^(i * weight)
		uint16* s = &fSyndromes[(size_t)(j % fStride) * fNpar];
		const uint32 logd = sLog[d];
		uint32 acc = 0;
		s[0] ^= d;
		for (int32 i = 1; i < fNpar; i++) {
			acc += weight;
			if (acc >= 65535)
				acc -= 65535;
			s[i] ^= sExp[logd + acc];
		}
	}
}


// Returns the number of errors (> 0), 0 if there are none, -1 if beyond repair.
static int
DecodePart(int64 strides, int32 n, int64 stride, int64 part, const uint16* E,
	std::vector<RepairEngine::Fix>& fixes)
{
	bool any = false;
	for (int i = 0; i < n; i++)
		any = any || E[i] != 0;
	if (!any)
		return 0;

	// Berlekamp-Massey
	std::vector<uint16> C(n + 1, 0), B(n + 1, 0), T;
	C[0] = B[0] = 1;
	int L = 0, m = 1;
	uint16 b = 1;
	for (int i = 0; i < n; i++) {
		uint16 d = E[i];
		for (int j = 1; j <= L; j++)
			d ^= Mul(C[j], E[i - j]);
		if (d == 0) {
			m++;
			continue;
		}
		T = C;
		const uint16 q = Div(d, b);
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

	std::vector<uint16> omega(n, 0);
	for (int i = 0; i < n; i++) {
		for (int j = 0; j <= i && j <= L; j++)
			omega[i] ^= Mul(C[j], E[i - j]);
	}

	// Chien search: stride k has the locator alpha^(strides - k)
	std::vector<RepairEngine::Fix> found;
	for (int64 k = 1; k <= strides; k++) {
		const int64 e = strides - k;
		const int64 inv = (65535 - e % 65535) % 65535;
		uint16 lambda = 0;
		for (int j = 0; j <= L; j++)
			lambda ^= MulExp(C[j], inv * j);
		if (lambda != 0)
			continue;
		uint16 om = 0;
		for (int j = 0; j < n; j++)
			om ^= MulExp(omega[j], inv * j);
		uint16 der = 0;
		for (int j = 1; j <= L; j += 2)
			der ^= MulExp(C[j], inv * (j - 1));
		if (der == 0)
			return -1;
		const uint16 magnitude = Mul(MulExp(1, e), Div(om, der));
		found.push_back({ k * stride + part, magnitude });
		if ((int)found.size() > L)
			return -1;
	}
	if ((int)found.size() != L)
		return -1;
	fixes.insert(fixes.end(), found.begin(), found.end());
	return L;
}


int
RepairEngine::Decode(const std::vector<uint16>& syndromes, std::vector<Fix>& fixes,
	int32& badParts) const
{
	fixes.clear();
	badParts = 0;
	if (!Valid() || syndromes.size() != (size_t)fStride * fNpar)
		return -1;
	bool hopeless = false;
	std::vector<uint16> E(fNpar);
	for (int64 part = 0; part < fStride; part++) {
		for (int32 i = 0; i < fNpar; i++)
			E[i] = fSyndromes[(size_t)part * fNpar + i] ^ syndromes[(size_t)part + i * fStride];
		const int n = DecodePart(fStrides, fNpar, fStride, part, E.data(), fixes);
		if (n != 0)
			badParts++;
		if (n < 0)
			hopeless = true;
	}
	if (hopeless) {
		fixes.clear();
		return -1;
	}
	return badParts == 0 ? 0 : 1;
}

