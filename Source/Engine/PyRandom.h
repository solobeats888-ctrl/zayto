#pragma once
// Generador de números al azar IDÉNTICO al de Python (random.Random: Mersenne Twister
// MT19937 + los mismos algoritmos de random(), choice(), choices() y shuffle()).
// Así el plugin genera exactamente lo mismo que el prototipo Python que escuchaste:
// misma semilla + mismos parámetros = mismas notas.
#include <cstdint>
#include <vector>
#include <algorithm>
#include <stdexcept>

namespace zy
{
class PyRandom
{
public:
    explicit PyRandom (long long seed) { seedInt (seed); }

    void seedInt (long long seed)
    {
        unsigned long long n = (unsigned long long) (seed < 0 ? -seed : seed);
        std::vector<uint32_t> key;
        do { key.push_back ((uint32_t) (n & 0xffffffffULL)); n >>= 32; } while (n != 0);
        initByArray (key);
    }

    uint32_t genrandUint32()
    {
        static const uint32_t mag01[2] = { 0x0u, 0x9908b0dfu };
        uint32_t y;
        if (mti >= N)
        {
            int kk;
            for (kk = 0; kk < N - M; kk++)
            {
                y = (mt[kk] & 0x80000000u) | (mt[kk + 1] & 0x7fffffffu);
                mt[kk] = mt[kk + M] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            for (; kk < N - 1; kk++)
            {
                y = (mt[kk] & 0x80000000u) | (mt[kk + 1] & 0x7fffffffu);
                mt[kk] = mt[kk + (M - N)] ^ (y >> 1) ^ mag01[y & 0x1u];
            }
            y = (mt[N - 1] & 0x80000000u) | (mt[0] & 0x7fffffffu);
            mt[N - 1] = mt[M - 1] ^ (y >> 1) ^ mag01[y & 0x1u];
            mti = 0;
        }
        y = mt[mti++];
        y ^= (y >> 11);
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        y ^= (y >> 18);
        return y;
    }

    // random.random()
    double random()
    {
        uint32_t a = genrandUint32() >> 5, b = genrandUint32() >> 6;
        return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
    }

    uint32_t getrandbits (int k) { return k <= 0 ? 0u : genrandUint32() >> (32 - k); }

    // random._randbelow (n > 0)
    int randbelow (int n)
    {
        int k = 0;
        for (unsigned v = (unsigned) n; v; v >>= 1) ++k;   // n.bit_length()
        uint32_t r = getrandbits (k);
        while ((long long) r >= n) r = getrandbits (k);
        return (int) r;
    }

    template <typename T> const T& choice (const std::vector<T>& v) { return v[(size_t) randbelow ((int) v.size())]; }
    template <typename T> T choiceCopy (const std::vector<T>& v) { return v[(size_t) randbelow ((int) v.size())]; }

    // random.choices(population, weights)[0]  -> índice elegido
    int choicesIndex (const std::vector<double>& weights)
    {
        std::vector<double> cum;
        double acc = 0.0;
        bool first = true;
        for (double w : weights) { acc = first ? w : acc + w; first = false; cum.push_back (acc); }
        const double total = cum.back() + 0.0;
        const double x = random() * total;
        // bisect_right(cum, x, 0, hi=n-1)
        int lo = 0, hi = (int) cum.size() - 1;
        while (lo < hi) { int mid = (lo + hi) / 2; if (x < cum[(size_t) mid]) hi = mid; else lo = mid + 1; }
        return lo;
    }

    template <typename T> void shuffle (std::vector<T>& x)
    {
        for (int i = (int) x.size() - 1; i >= 1; --i)
        {
            int j = randbelow (i + 1);
            std::swap (x[(size_t) i], x[(size_t) j]);
        }
    }

private:
    static constexpr int N = 624, M = 397;
    uint32_t mt[N] {};
    int mti = N + 1;

    void initGenrand (uint32_t s)
    {
        mt[0] = s;
        for (mti = 1; mti < N; mti++)
            mt[mti] = (1812433253u * (mt[mti - 1] ^ (mt[mti - 1] >> 30)) + (uint32_t) mti);
    }

    void initByArray (const std::vector<uint32_t>& key)
    {
        initGenrand (19650218u);
        int i = 1, j = 0;
        const int keyLen = (int) key.size();
        int k = (N > keyLen ? N : keyLen);
        for (; k; k--)
        {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525u)) + key[(size_t) j] + (uint32_t) j;
            i++; j++;
            if (i >= N) { mt[0] = mt[N - 1]; i = 1; }
            if (j >= keyLen) j = 0;
        }
        for (k = N - 1; k; k--)
        {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941u)) - (uint32_t) i;
            i++;
            if (i >= N) { mt[0] = mt[N - 1]; i = 1; }
        }
        mt[0] = 0x80000000u;
        mti = N;
    }
};
}
