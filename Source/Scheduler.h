#pragma once
// Reproductor del preview.
//
// Antes: el preview copiaba la posición de FL y la "doblaba" al largo de la melodía. Con
// un pattern vacío de FL (1 compás) la posición volvía a 0 cada compás y solo sonaba el
// compás 1. Además los note-off se buscaban antes que los note-on dentro de cada bloque:
// una nota más corta que el bloque de audio perdía su note-off y quedaba colgada.
//
// Ahora: una lista de eventos ordenada (note-off antes que note-on en el mismo tick) que se
// arma fuera del hilo de audio con LAS MISMAS notas que se exportan, y un reloj propio que
// solo toma el tempo de FL (y el lugar dentro del compás cuando FL arranca). Nunca salta
// por los loops de FL. LOOP prendido: vuelve al principio; apagado: se detiene al final.
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
#include <memory>

namespace zy
{
struct SEvent
{
    double tick;       // relativo al inicio del rango que se escucha
    int part;          // 0 = melodía, 1 = acordes
    int pitch, vel;    // vel 0 = note-off
};

struct Schedule
{
    std::vector<SEvent> events;   // ordenados
    double length = 0;            // largo del rango, en ticks (960 PPQ)
    double startTick = 0;         // dónde empieza el rango dentro de la composición
};

struct NoteIn { int part, pitch, start, len, vel; };

// Arma la lista de eventos del rango [from, to). Cada nota tiene su note-off, como mucho
// en el final del rango. Notas iguales que se pisan se cortan antes de la siguiente.
inline std::shared_ptr<const Schedule> buildSchedule (const std::vector<NoteIn>& notes, int from, int to)
{
    auto s = std::make_shared<Schedule>();
    s->length = to - from;
    s->startTick = from;
    std::vector<NoteIn> in;
    for (auto& n : notes)
        if (n.start >= from && n.start < to && n.len > 0) in.push_back (n);
    std::sort (in.begin(), in.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    // misma nota, misma parte, superpuestas: la anterior termina donde empieza la nueva
    for (size_t i = 0; i < in.size(); ++i)
        for (size_t j = i + 1; j < in.size(); ++j)
            if (in[j].part == in[i].part && in[j].pitch == in[i].pitch)
            {
                if (in[j].start < in[i].start + in[i].len) in[i].len = std::max (1, in[j].start - in[i].start);
                break;
            }
    for (auto& n : in)
    {
        if (n.start - from >= s->length) continue;
        const double on = n.start - from;
        const double off = std::min ((double) (n.start + n.len - from), s->length);
        s->events.push_back ({ on, n.part, n.pitch, std::max (1, std::min (127, n.vel)) });
        s->events.push_back ({ off, n.part, n.pitch, 0 });
    }
    std::stable_sort (s->events.begin(), s->events.end(), [] (const SEvent& a, const SEvent& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        return (a.vel == 0) && (b.vel != 0);      // note-off primero
    });
    return s;
}

// Reloj del preview. Se usa solo desde el hilo de audio.
class Scheduler
{
public:
    struct Out { int sample, part, pitch, vel; };   // vel 0 = note-off

    void setSchedule (std::shared_ptr<const Schedule> s, std::vector<Out>& out)
    {
        releaseAll (0, out);
        sched = std::move (s);
        pos = 0; idx = 0; finished = false;
    }
    void restart (std::vector<Out>& out, double startPos = 0)
    {
        releaseAll (0, out);
        pos = startPos; finished = false;
        idx = 0;
        if (sched) while (idx < sched->events.size() && sched->events[idx].tick < pos) ++idx;
    }
    void stop (std::vector<Out>& out) { releaseAll (0, out); finished = true; }

    // Avanza n muestras a "rate" ticks por muestra.
    void process (int n, double rate, bool loop, std::vector<Out>& out)
    {
        if (! sched || finished || sched->length <= 0 || rate <= 0) return;
        const auto& ev = sched->events;
        double sampleBase = 0;
        double remaining = n;
        int guard = 0;
        while (remaining > 1e-9 && ! finished && guard++ < 64)
        {
            const double segEnd = std::min (pos + remaining * rate, sched->length);
            const bool hitsEnd = pos + remaining * rate >= sched->length;
            auto toSample = [&] (double t) {
                int s = (int) std::floor (sampleBase + (t - pos) / rate);
                return std::max (0, std::min (n - 1, s));
            };
            while (idx < ev.size() && (ev[idx].tick < segEnd || (hitsEnd && ev[idx].tick <= sched->length)))
            {
                const auto& e = ev[idx++];
                emit (toSample (e.tick), e.part, e.pitch, e.vel, out);
            }
            const double used = (segEnd - pos) / rate;
            sampleBase += used;
            remaining -= used;
            pos = segEnd;
            if (hitsEnd)
            {
                releaseAll (std::max (0, std::min (n - 1, (int) std::floor (sampleBase))), out);
                if (loop) { pos = 0; idx = 0; }
                else { finished = true; }
            }
        }
    }

    bool isFinished() const { return finished; }
    double position() const { return pos; }
    const Schedule* schedule() const { return sched.get(); }
    int heldCount() const
    {
        int c = 0;
        for (auto& p : held) for (auto h : p) c += h ? 1 : 0;
        return c;
    }

private:
    void emit (int sample, int part, int pitch, int vel, std::vector<Out>& out)
    {
        auto& h = held[(size_t) part][(size_t) pitch];
        if (vel > 0)
        {
            if (h) out.push_back ({ sample, part, pitch, 0 });
            out.push_back ({ sample, part, pitch, vel });
            h = true;
        }
        else if (h)
        {
            out.push_back ({ sample, part, pitch, 0 });
            h = false;
        }
    }
    void releaseAll (int sample, std::vector<Out>& out)
    {
        for (int p = 0; p < 2; ++p)
            for (int k = 0; k < 128; ++k)
                if (held[(size_t) p][(size_t) k]) { out.push_back ({ sample, p, k, 0 }); held[(size_t) p][(size_t) k] = false; }
    }

    std::shared_ptr<const Schedule> sched;
    double pos = 0;
    size_t idx = 0;
    bool finished = false;
    std::array<std::array<bool, 128>, 2> held {};
};
}
