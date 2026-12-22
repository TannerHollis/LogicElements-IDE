#include "stdafx.h"
#include "HelpManager.h"

void HelpManager::initializeCatalogDsp()
{
    // =========================================================================
    // 5. Signal Conditioning & DSP Elements
    // =========================================================================







    // =========================================================================
    // 12. Phasor Shift (Protection / Control)
    // =========================================================================
    {
        ElementDocInfo d;
        d.typeId = "PHASOR_SHIFT";
        d.displayName = "Phasor Shift";
        d.category = "Complex Math & Phasors";
        d.standard = "DSP / Math";
        d.summary = "Rotates a complex phasor by an arbitrary angle in degrees";
        d.detailedDescription = "Multiplies complex phasor by exp(j * theta_rad).";
        d.formulaOrTiming = 
            "Real' = Real * cos(theta) - Imag * sin(theta)\n"
            "Imag' = Real * sin(theta) + Imag * cos(theta)";
        d.inputs = {
            {"PhasorIn", "Complex Phasor", "Input complex phasor to rotate"},
            {"AngleDeg", "Float", "Optional dynamic rotation angle in degrees override"}
        };
        d.outputs = {
            {"PhasorOut", "Complex Phasor", "Rotated complex phasor"}
        };
        d.parameters = {
            {"angle_deg", "Float", "0.0", "Static phase shift angle in degrees (-360 to +360)"}
        };
        d.markdownFile = "ELEMENTS.md";
        registerDoc(d);
    }

    // =========================================================================
    // 13. Advanced DSP Elements
    // =========================================================================







}

void HelpManager::initializeCatalogDspProt()
{
    initializeCatalogProtection();
    initializeCatalogDsp();
}
