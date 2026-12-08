// ------------------------------------------------
// AeroCoefficient.hppの実装
// ------------------------------------------------

#include "AeroCoefficient.hpp"

// disable all warnings of fast-cpp-csv-parser
#pragma warning(push, 0)
#include <fast-cpp-csv-parser/csv.h>
#pragma warning(pop)

#include "app/CommandLine.hpp"
#include "math/Algorithm.hpp"

size_t getLowerIndex(const std::vector<Internal::AeroCoefSpec>& spec, double Mach_num) {
    const auto it = std::lower_bound(
        spec.begin() + 1,
        spec.end() - 1,
        Internal::AeroCoefSpec{.Mach_num = Mach_num},
        [](const Internal::AeroCoefSpec& s1, const Internal::AeroCoefSpec& s2) { return s1.Mach_num < s2.Mach_num; });
    return std::distance(spec.begin(), it) - 1;
}

void AeroCoefficientStorage::init(const std::string& filename) {
    if (filename.empty()) {
        return;
    }

    try {
        io::CSVReader<7> csv("input/aero_coef/" + filename);
        csv.read_header(io::ignore_extra_column,
                        "Mach_num[-]",
                        "Cp_from_nose[m]",
                        "Cp_a[m/rad]",
                        "Cd_i",
                        "Cd_f",
                        "Cd_a2[/rad^2]",
                        "Cna");

        Internal::AeroCoefSpec spec;
        while (csv.read_row(spec.Mach_num, spec.Cp, spec.Cp_a, spec.Cd_i, spec.Cd_f, spec.Cd_a2, spec.Cna)) {
            m_aeroCoefSpec.emplace_back(spec);
        }

        m_isTimeSeries = true;
    } catch (const std::exception& e) {
        CommandLine::PrintInfo(PrintInfoType::Error, "While reading aero coefficient file.", e.what());
    }
}

AeroCoefficient AeroCoefficientStorage::valuesIn(double Mach_num, double attackAngle, bool combustionEnded) const {
    Internal::AeroCoefSpec spec;

    // No csv file or csv has only one row
    if (m_aeroCoefSpec.size() == 1) {
        spec = m_aeroCoefSpec[0];
    } else {
        // lower than minimum Mach number
        if (const auto& minAeroCoef = m_aeroCoefSpec[0]; Mach_num < minAeroCoef.Mach_num) {
            spec = minAeroCoef;
        }
        // higher than maximum Mach number
        else if (const auto& maxAeroCoef = m_aeroCoefSpec[m_aeroCoefSpec.size() - 1]; Mach_num > maxAeroCoef.Mach_num) {
            spec = maxAeroCoef;
        }
        // lerp
        else {
            const size_t i = getLowerIndex(m_aeroCoefSpec, Mach_num);

            const auto& refSpec1 = m_aeroCoefSpec[i];
            const auto& refSpec2 = m_aeroCoefSpec[i + 1];

            const double Mach_num1 = refSpec1.Mach_num;
            const double Mach_num2 = refSpec2.Mach_num;

            spec = {
                .Mach_num = Mach_num,
                .Cp       = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cp, refSpec2.Cp),
                .Cp_a     = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cp_a, refSpec2.Cp_a),
                .Cd_i     = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cd_i, refSpec2.Cd_i),
                .Cd_f     = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cd_f, refSpec2.Cd_f),
                .Cd_a2    = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cd_a2, refSpec2.Cd_a2),
                .Cna      = Algorithm::Lerp(Mach_num, Mach_num1, Mach_num2, refSpec1.Cna, refSpec2.Cna),
            };
        };
    }

    return AeroCoefficient{
        .Cp  = m_constant.Cp + spec.Cp + spec.Cp_a * attackAngle,
        .Cd  = m_constant.Cd + (combustionEnded ? spec.Cd_f : spec.Cd_i) + spec.Cd_a2 * attackAngle * attackAngle,
        .Cna = m_constant.Cna + spec.Cna};
}
