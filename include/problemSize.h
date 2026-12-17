#ifndef OCLFE_PROBLEM_SIZE_H
#define OCLFE_PROBLEM_SIZE_H

// ===========================================================================
//  Espelho da matemática de particionamento da HARMONY (partitioning.cpp).
//  Header puro: sem OpenCL, sem MPI, sem estado de runtime.
//  Objetivo: obter problemSize = DevicePartition::element_count no extrator.
// ===========================================================================

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace oclfe::partition {

// ---------------------------------------------------------------------------
// Estruturas espelhadas
// ---------------------------------------------------------------------------
struct DomainSpec {
    std::size_t global_elements   = 0;   // PartitionSpec.global_elements
    std::size_t units_per_element = 1;   // PartitionSpec.units_per_element
    std::size_t bytes_per_unit    = 0;   // PartitionSpec.bytes_per_unit
    std::size_t granularity       = 1;   // PartitionSpec.granularity

    bool valid() const noexcept {
        return global_elements > 0 && units_per_element > 0 &&
               bytes_per_unit > 0 && granularity > 0;
    }
    std::size_t element_bytes() const noexcept {
        return units_per_element * bytes_per_unit;
    }
};

struct DevicePartition {
    int         device_global_index = -1;
    int         owning_rank         = -1;
    int         local_index         = -1;   // -1 se outro rank é o dono
    std::size_t global_offset       = 0;
    std::size_t element_count       = 0;    // <-- problemSize
};

// ---------------------------------------------------------------------------
// Regra de alinhamento (idêntica a Runtime::Impl::cut_unit)
// ---------------------------------------------------------------------------
inline constexpr std::size_t kLaunchAlignment = 256;

inline std::size_t cut_unit(std::size_t global_elements,
                            std::size_t granularity,
                            std::size_t parts) noexcept
{
    const std::size_t gran = std::max<std::size_t>(1, granularity);
    if (gran < kLaunchAlignment &&
        kLaunchAlignment % gran == 0 &&
        global_elements / kLaunchAlignment >= parts)
        return kLaunchAlignment;
    return gran;
}

// ---------------------------------------------------------------------------
// Cargas cumulativas
// ---------------------------------------------------------------------------
inline std::vector<float> equal_cumulative_loads(std::size_t parts)
{
    std::vector<float> L(parts, 1.0f);
    for (std::size_t i = 0; i < parts; ++i)
        L[i] = static_cast<float>(static_cast<double>(i + 1) /
                                  static_cast<double>(parts));
    if (parts) L.back() = 1.0f;
    return L;
}

// Sanitiza: finito, em [0,1], não-decrescente, último == 1.
// Retorna {} se houver valor não-finito (mesma semântica do original).
inline std::vector<float> sanitize_cumulative(const std::vector<float>& loads)
{
    std::vector<float> c = loads;
    if (c.empty()) return {};
    float prev = 0.0f;
    for (float& v : c) {
        if (!std::isfinite(v)) return {};
        v = std::clamp(std::max(v, prev), 0.0f, 1.0f);
        prev = v;
    }
    c.back() = 1.0f;
    return c;
}

// ---------------------------------------------------------------------------
// Mapeamento dispositivo global -> rank / índice local
// ---------------------------------------------------------------------------
inline std::size_t total_devices(const std::vector<int>& counts) noexcept
{
    std::size_t t = 0;
    for (int c : counts) if (c > 0) t += static_cast<std::size_t>(c);
    return t;
}

inline int owner_rank_of_global_device(const std::vector<int>& counts, int g) noexcept
{
    int acc = 0;
    for (std::size_t r = 0; r < counts.size(); ++r) {
        if (g < acc + counts[r]) return static_cast<int>(r);
        acc += counts[r];
    }
    return counts.empty() ? -1 : static_cast<int>(counts.size()) - 1;
}

inline int local_index_of_global_device(const std::vector<int>& counts,
                                        int g, int observer_rank) noexcept
{
    int acc = 0;
    for (std::size_t r = 0; r < counts.size(); ++r) {
        if (g < acc + counts[r])
            return (static_cast<int>(r) == observer_rank) ? (g - acc) : -1;
        acc += counts[r];
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Núcleo: réplica de Runtime::Impl::partitions_from_loads
//   loads.size() deve ser igual a total_devices(device_counts_per_rank).
//   observer_rank = -1 -> "modo planejador" (todos os local_index = -1).
// ---------------------------------------------------------------------------
inline std::vector<DevicePartition>
partitions_from_loads(const DomainSpec& dom,
                      const std::vector<int>& device_counts_per_rank,
                      const std::vector<float>& loads,
                      int observer_rank = -1)
{
    std::vector<DevicePartition> out;
    if (!dom.valid() || loads.empty()) return out;

    const std::size_t n    = dom.global_elements;
    const std::size_t gran = std::max<std::size_t>(1, dom.granularity);

    const std::vector<float> cumulative = sanitize_cumulative(loads);
    if (cumulative.empty()) return out;

    const std::size_t parts = cumulative.size();
    std::vector<std::size_t> cuts(parts + 1, 0);
    const std::size_t unit        = cut_unit(n, gran, parts);
    const std::size_t total_units = n / unit;

    if (total_units >= parts) {
        // Cortes em unidades inteiras; ao menos uma unidade por partição.
        for (std::size_t i = 0; i + 1 < parts; ++i) {
            const double raw = static_cast<double>(cumulative[i]) *
                               static_cast<double>(total_units);
            const std::size_t min_cut = cuts[i] / unit + 1;
            const std::size_t max_cut = total_units - (parts - (i + 1));
            if (min_cut > max_cut) return {};            // rede de segurança
            const std::size_t q = static_cast<std::size_t>(std::llround(raw));
            cuts[i + 1] = std::clamp<std::size_t>(q, min_cut, max_cut) * unit;
        }
    } else {
        // Menos unidades que dispositivos: algumas partições ficam vazias.
        for (std::size_t i = 0; i + 1 < parts; ++i) {
            const double raw = static_cast<double>(cumulative[i]) *
                               static_cast<double>(n);
            const std::size_t cut =
                (static_cast<std::size_t>(std::llround(raw)) / gran) * gran;
            cuts[i + 1] = std::clamp(cut, cuts[i], n);
        }
    }
    cuts.back() = n;   // a última partição absorve o resto

    out.reserve(parts);
    for (std::size_t g = 0; g < parts; ++g) {
        DevicePartition dp;
        dp.device_global_index = static_cast<int>(g);
        dp.owning_rank = owner_rank_of_global_device(device_counts_per_rank,
                                                     static_cast<int>(g));
        dp.local_index = local_index_of_global_device(device_counts_per_rank,
                                                      static_cast<int>(g),
                                                      observer_rank);
        dp.global_offset = cuts[g];
        dp.element_count = cuts[g + 1] - cuts[g];
        out.push_back(dp);
    }
    return out;
}

// Réplica de Runtime::Impl::loads_from_partitions
inline std::vector<float>
loads_from_partitions(const DomainSpec& dom,
                      const std::vector<DevicePartition>& parts)
{
    std::vector<float> loads(parts.size(), 1.0f);
    if (!dom.valid() || parts.empty()) return loads;
    const double total = static_cast<double>(dom.global_elements);
    for (std::size_t i = 0; i < parts.size(); ++i) {
        const std::size_t end = parts[i].global_offset + parts[i].element_count;
        loads[i] = static_cast<float>(static_cast<double>(end) / total);
        if (i > 0 && loads[i] < loads[i - 1]) loads[i] = loads[i - 1];
        if (loads[i] > 1.0f) loads[i] = 1.0f;
    }
    loads.back() = 1.0f;
    return loads;
}

// ---------------------------------------------------------------------------
// Conveniências
// ---------------------------------------------------------------------------
inline std::vector<DevicePartition>
equal_partitions(const DomainSpec& dom,
                 const std::vector<int>& device_counts_per_rank,
                 int observer_rank = -1)
{
    const std::size_t D = total_devices(device_counts_per_rank);
    if (D == 0) return {};
    return partitions_from_loads(dom, device_counts_per_rank,
                                 equal_cumulative_loads(D), observer_rank);
}

// problemSize de cada dispositivo, na ordem do índice global.
inline std::vector<std::uint64_t>
problem_sizes(const DomainSpec& dom,
              const std::vector<int>& device_counts_per_rank,
              const std::vector<float>& loads = {})
{
    const std::size_t D = total_devices(device_counts_per_rank);
    if (D == 0) return {};
    const std::vector<float> L = loads.empty() ? equal_cumulative_loads(D) : loads;
    if (L.size() != D) return {};
    const auto parts = partitions_from_loads(dom, device_counts_per_rank, L);
    std::vector<std::uint64_t> out;
    out.reserve(parts.size());
    for (const auto& p : parts)
        out.push_back(static_cast<std::uint64_t>(p.element_count));
    return out;
}

inline std::uint64_t
problem_size_for_device(const DomainSpec& dom,
                        const std::vector<int>& device_counts_per_rank,
                        int device_global_index,
                        const std::vector<float>& loads = {})
{
    const auto sizes = problem_sizes(dom, device_counts_per_rank, loads);
    if (device_global_index < 0 ||
        static_cast<std::size_t>(device_global_index) >= sizes.size())
        return 0;
    return sizes[static_cast<std::size_t>(device_global_index)];
}

// ---------------------------------------------------------------------------
// Varredura de tamanhos LEGAIS para o dataset
// ---------------------------------------------------------------------------
struct ProblemSizeSample {
    int           device_global_index = -1;
    std::uint64_t problem_size        = 0;
    float         cumulative_load     = 1.0f;   // L_i que gerou o corte
};

inline std::vector<ProblemSizeSample>
sweep_problem_sizes(const DomainSpec& dom,
                    const std::vector<int>& device_counts_per_rank,
                    int steps = 50)
{
    std::vector<ProblemSizeSample> out;
    const std::size_t D = total_devices(device_counts_per_rank);
    if (D == 0 || !dom.valid() || steps < 2) return out;

    std::set<std::pair<int, std::uint64_t>> seen;
    const std::vector<float> base = equal_cumulative_loads(D);

    auto collect = [&](const std::vector<float>& L) {
        const auto parts = partitions_from_loads(dom, device_counts_per_rank, L);
        for (const auto& p : parts) {
            if (p.element_count == 0) continue;                  // partições vazias fora
            const auto key = std::make_pair(p.device_global_index,
                                            static_cast<std::uint64_t>(p.element_count));
            if (!seen.insert(key).second) continue;              // dedup do arredondamento
            out.push_back({p.device_global_index,
                           static_cast<std::uint64_t>(p.element_count),
                           L[static_cast<std::size_t>(p.device_global_index)]});
        }
    };

    collect(base);
    // Move um corte interno por vez, mantendo os demais na divisão igual.
    for (std::size_t j = 0; j + 1 < D; ++j)
        for (int k = 1; k < steps; ++k) {
            std::vector<float> L = base;
            L[j] = static_cast<float>(k) / static_cast<float>(steps);
            collect(L);
        }
    return out;
}

// ---------------------------------------------------------------------------
// Construtores auxiliares
// ---------------------------------------------------------------------------
inline std::vector<int> device_counts_uniform(int ranks, int devices_per_rank)
{
    if (ranks <= 0 || devices_per_rank <= 0) return {};
    return std::vector<int>(static_cast<std::size_t>(ranks), devices_per_rank);
}

// Aceita "8", "2,2,2,2" ou "2;2;2;2".
inline std::vector<int> parse_device_counts(const std::string& spec)
{
    std::string s = spec;
    std::replace(s.begin(), s.end(), ';', ',');
    std::vector<int> out;
    std::istringstream iss(s);
    std::string tok;
    while (std::getline(iss, tok, ',')) {
        try {
            const int v = std::stoi(tok);
            if (v > 0) out.push_back(v);
        } catch (...) { return {}; }
    }
    return out;
}

// Malha 3D particionada por faces (caso SIH: G = Nx*Ny).
inline DomainSpec mesh_domain(std::size_t nx, std::size_t ny, std::size_t nz,
                              std::size_t values_per_element,
                              std::size_t bytes_per_value)
{
    DomainSpec d;
    d.global_elements   = nx * ny * nz;
    d.units_per_element = values_per_element;
    d.bytes_per_unit    = bytes_per_value;
    d.granularity       = nx * ny;
    return d;
}

inline std::string to_string(const std::vector<DevicePartition>& parts)
{
    std::ostringstream os;
    os << "Dev\tRank\tOffset\tElements\n";
    for (const auto& p : parts)
        os << p.device_global_index << '\t' << p.owning_rank << '\t'
           << p.global_offset << '\t' << p.element_count << '\n';
    return os.str();
}

} // namespace oclfe::partition

#endif // OCLFE_PROBLEM_SIZE_H