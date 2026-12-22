/*
 * The contents of this file are subject to the Mozilla Public
 * License Version 1.1 (the "License"); you may not use this file
 * except in compliance with the License. You may obtain a copy of
 * the License at http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS
 * IS" basis, WITHOUT WARRANTY OF ANY KIND, either express or
 * implied. See the License for the specific language governing
 * rights and limitations under the License.
 *
 * Contributor(s):
 *      Chema Gonzalez <chemag@gmail.com>
 */

#include "src/impl.h"

namespace mp4v2 {
namespace impl {

///////////////////////////////////////////////////////////////////////////////

/*
 * HvcCSizeTableProperty is a special version of the MP4TableProperty -
 * the BytesProperty will need to set the value before it can read
 * from the file. This is similar to SizeTableProperty in atom_avcC.cpp.
 */
class HvcCSizeTableProperty : public MP4TableProperty
{
public:
    HvcCSizeTableProperty(MP4Atom& parentAtom, const char *name, MP4IntegerProperty *pCountProperty) :
            MP4TableProperty(parentAtom, name, pCountProperty) {};
protected:
    void ReadEntry(MP4File& file, uint32_t index) {
        // Each table entry has a size (16-bit), followed by the NAL unit data
        // first, read the length
        m_pProperties[0]->Read(file, index);
        MP4IntegerProperty *pIntProp = (MP4IntegerProperty *)m_pProperties[0];
        // set the size in the bytes property
        MP4BytesProperty *pBytesProp = (MP4BytesProperty *)m_pProperties[1];
        pBytesProp->SetValueSize(pIntProp->GetValue(index), index);
        // And read the bytes
        m_pProperties[1]->Read(file, index);
    };
private:
    HvcCSizeTableProperty();
    HvcCSizeTableProperty ( const HvcCSizeTableProperty &src );
    HvcCSizeTableProperty &operator= ( const HvcCSizeTableProperty &src );
};

/*
 * HvcCNalArrayProperty represents one NAL unit array in the hvcC atom.
 * Each array has:
 * - array_completeness (1 bit) + reserved (1 bit) + NAL_unit_type (6 bits)
 * - numNalus (16 bits)
 * - For each NAL: nalUnitLength (16 bits) + nalUnit (bytes)
 */
class HvcCNalArrayProperty : public MP4TableProperty
{
public:
    HvcCNalArrayProperty(MP4Atom& parentAtom, const char *name, MP4IntegerProperty *pCountProperty) :
            MP4TableProperty(parentAtom, name, pCountProperty) {};
protected:
    void ReadEntry(MP4File& file, uint32_t index);
private:
    HvcCNalArrayProperty();
    HvcCNalArrayProperty ( const HvcCNalArrayProperty &src );
    HvcCNalArrayProperty &operator= ( const HvcCNalArrayProperty &src );
};

void HvcCNalArrayProperty::ReadEntry(MP4File& file, uint32_t index)
{
    // Read the array header (1 byte: completeness + type)
    m_pProperties[0]->Read(file, index);

    // Read the NAL count (16 bits)
    m_pProperties[1]->Read(file, index);
    MP4Integer16Property *pCountProp = (MP4Integer16Property *)m_pProperties[1];
    uint16_t nalCount = pCountProp->GetValue(index);

    // The NAL units themselves are in nested tables, but for simplicity
    // we'll store them as opaque data that includes all NAL units for this array
    // This is handled by the parent atom's custom read logic

    // For now, just read the remaining properties
    for (uint32_t i = 2; i < m_pProperties.Size(); i++) {
        m_pProperties[i]->Read(file, index);
    }
}

MP4HvcCAtom::MP4HvcCAtom(MP4File &file)
        : MP4Atom(file, "hvcC")
{
    // Configuration version (always 1)
    AddProperty( new MP4Integer8Property(*this, "configurationVersion")); /* 0 */

    // general_profile_space (2 bits) + general_tier_flag (1 bit) + general_profile_idc (5 bits)
    AddProperty( new MP4BitfieldProperty(*this, "general_profile_space", 2)); /* 1 */
    AddProperty( new MP4BitfieldProperty(*this, "general_tier_flag", 1)); /* 2 */
    AddProperty( new MP4BitfieldProperty(*this, "general_profile_idc", 5)); /* 3 */

    // general_profile_compatibility_flags (32 bits)
    AddProperty( new MP4Integer32Property(*this, "general_profile_compatibility_flags")); /* 4 */

    // general_constraint_indicator_flags (48 bits = 6 bytes)
    AddProperty( new MP4BytesProperty(*this, "general_constraint_indicator_flags", 6)); /* 5 */

    // general_level_idc (8 bits)
    AddProperty( new MP4Integer8Property(*this, "general_level_idc")); /* 6 */

    // reserved (4 bits, 0xF) + min_spatial_segmentation_idc (12 bits)
    AddProperty( new MP4BitfieldProperty(*this, "reserved1", 4)); /* 7 */
    AddProperty( new MP4BitfieldProperty(*this, "min_spatial_segmentation_idc", 12)); /* 8 */

    // reserved (6 bits, 0x3F) + parallelismType (2 bits)
    AddProperty( new MP4BitfieldProperty(*this, "reserved2", 6)); /* 9 */
    AddProperty( new MP4BitfieldProperty(*this, "parallelismType", 2)); /* 10 */

    // reserved (6 bits, 0x3F) + chromaFormat (2 bits)
    AddProperty( new MP4BitfieldProperty(*this, "reserved3", 6)); /* 11 */
    AddProperty( new MP4BitfieldProperty(*this, "chromaFormat", 2)); /* 12 */

    // reserved (5 bits, 0x1F) + bitDepthLumaMinus8 (3 bits)
    AddProperty( new MP4BitfieldProperty(*this, "reserved4", 5)); /* 13 */
    AddProperty( new MP4BitfieldProperty(*this, "bitDepthLumaMinus8", 3)); /* 14 */

    // reserved (5 bits, 0x1F) + bitDepthChromaMinus8 (3 bits)
    AddProperty( new MP4BitfieldProperty(*this, "reserved5", 5)); /* 15 */
    AddProperty( new MP4BitfieldProperty(*this, "bitDepthChromaMinus8", 3)); /* 16 */

    // avgFrameRate (16 bits)
    AddProperty( new MP4Integer16Property(*this, "avgFrameRate")); /* 17 */

    // constantFrameRate (2 bits) + numTemporalLayers (3 bits) +
    // temporalIdNested (1 bit) + lengthSizeMinusOne (2 bits)
    AddProperty( new MP4BitfieldProperty(*this, "constantFrameRate", 2)); /* 18 */
    AddProperty( new MP4BitfieldProperty(*this, "numTemporalLayers", 3)); /* 19 */
    AddProperty( new MP4BitfieldProperty(*this, "temporalIdNested", 1)); /* 20 */
    AddProperty( new MP4BitfieldProperty(*this, "lengthSizeMinusOne", 2)); /* 21 */

    // numOfArrays (8 bits) - count of NAL unit arrays
    AddProperty( new MP4Integer8Property(*this, "numOfArrays")); /* 22 */

    // The NAL unit arrays are complex: each array has a type and contains
    // multiple NAL units. For simplicity, we store the raw bytes after numOfArrays
    // and provide helper functions to parse/build them.
    // This approach is simpler than deeply nested table properties.
    AddProperty( new MP4BytesProperty(*this, "nalArraysData")); /* 23 */
}

void MP4HvcCAtom::Generate()
{
    MP4Atom::Generate();

    // configurationVersion = 1
    ((MP4Integer8Property*)m_pProperties[0])->SetValue(1);

    // Set reserved fields to their required values
    m_pProperties[7]->SetReadOnly(false);
    ((MP4BitfieldProperty*)m_pProperties[7])->SetValue(0xF);  // reserved1
    m_pProperties[7]->SetReadOnly(true);

    m_pProperties[9]->SetReadOnly(false);
    ((MP4BitfieldProperty*)m_pProperties[9])->SetValue(0x3F); // reserved2
    m_pProperties[9]->SetReadOnly(true);

    m_pProperties[11]->SetReadOnly(false);
    ((MP4BitfieldProperty*)m_pProperties[11])->SetValue(0x3F); // reserved3
    m_pProperties[11]->SetReadOnly(true);

    m_pProperties[13]->SetReadOnly(false);
    ((MP4BitfieldProperty*)m_pProperties[13])->SetValue(0x1F); // reserved4
    m_pProperties[13]->SetReadOnly(true);

    m_pProperties[15]->SetReadOnly(false);
    ((MP4BitfieldProperty*)m_pProperties[15])->SetValue(0x1F); // reserved5
    m_pProperties[15]->SetReadOnly(true);

    // lengthSizeMinusOne defaults to 3 (4-byte NAL length fields)
    ((MP4BitfieldProperty*)m_pProperties[21])->SetValue(3);

    // numOfArrays defaults to 0
    ((MP4Integer8Property*)m_pProperties[22])->SetValue(0);
}

void MP4HvcCAtom::Read()
{
    // Read all fixed properties first
    ReadProperties(0, 23);

    // Get the number of NAL arrays
    uint8_t numArrays = ((MP4Integer8Property*)m_pProperties[22])->GetValue();

    if (numArrays > 0) {
        // Calculate how many bytes remain in the atom for NAL array data
        uint64_t remainingBytes = GetEnd() - m_File.GetPosition();

        if (remainingBytes > 0) {
            // Read all NAL array data as opaque bytes
            MP4BytesProperty* pNalData = (MP4BytesProperty*)m_pProperties[23];
            pNalData->SetValueSize(remainingBytes);
            pNalData->Read(m_File);
        }
    }

    Skip(); // Skip any remaining data
}

//
// Clone - clone my properties to destination atom
//
void MP4HvcCAtom::Clone(MP4HvcCAtom *dstAtom)
{
    // Start with defaults
    dstAtom->Generate();

    // Copy non-reserved properties
    // 0: configurationVersion (skip, set by Generate)

    // 1-3: profile_space, tier_flag, profile_idc
    MP4Property *dstProperty;

    dstProperty = dstAtom->GetProperty(1);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[1])->GetValue());

    dstProperty = dstAtom->GetProperty(2);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[2])->GetValue());

    dstProperty = dstAtom->GetProperty(3);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[3])->GetValue());

    // 4: profile_compatibility_flags
    dstProperty = dstAtom->GetProperty(4);
    ((MP4Integer32Property *)dstProperty)->SetValue(
        ((MP4Integer32Property *)m_pProperties[4])->GetValue());

    // 5: constraint_indicator_flags (6 bytes)
    dstProperty = dstAtom->GetProperty(5);
    uint8_t constraintFlags[6];
    ((MP4BytesProperty *)m_pProperties[5])->CopyValue(constraintFlags, 0);
    ((MP4BytesProperty *)dstProperty)->SetValue(constraintFlags, 6);

    // 6: level_idc
    dstProperty = dstAtom->GetProperty(6);
    ((MP4Integer8Property *)dstProperty)->SetValue(
        ((MP4Integer8Property *)m_pProperties[6])->GetValue());

    // 7-8: reserved1, min_spatial_segmentation_idc
    dstProperty = dstAtom->GetProperty(8);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[8])->GetValue());

    // 9-10: reserved2, parallelismType
    dstProperty = dstAtom->GetProperty(10);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[10])->GetValue());

    // 11-12: reserved3, chromaFormat
    dstProperty = dstAtom->GetProperty(12);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[12])->GetValue());

    // 13-14: reserved4, bitDepthLumaMinus8
    dstProperty = dstAtom->GetProperty(14);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[14])->GetValue());

    // 15-16: reserved5, bitDepthChromaMinus8
    dstProperty = dstAtom->GetProperty(16);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[16])->GetValue());

    // 17: avgFrameRate
    dstProperty = dstAtom->GetProperty(17);
    ((MP4Integer16Property *)dstProperty)->SetValue(
        ((MP4Integer16Property *)m_pProperties[17])->GetValue());

    // 18-21: constantFrameRate, numTemporalLayers, temporalIdNested, lengthSizeMinusOne
    dstProperty = dstAtom->GetProperty(18);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[18])->GetValue());

    dstProperty = dstAtom->GetProperty(19);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[19])->GetValue());

    dstProperty = dstAtom->GetProperty(20);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[20])->GetValue());

    dstProperty = dstAtom->GetProperty(21);
    ((MP4BitfieldProperty *)dstProperty)->SetValue(
        ((MP4BitfieldProperty *)m_pProperties[21])->GetValue());

    // 22: numOfArrays
    dstProperty = dstAtom->GetProperty(22);
    dstProperty->SetReadOnly(false);
    ((MP4Integer8Property *)dstProperty)->SetValue(
        ((MP4Integer8Property *)m_pProperties[22])->GetValue());
    dstProperty->SetReadOnly(true);

    // 23: nalArraysData (copy all NAL unit arrays)
    MP4BytesProperty* srcNalData = (MP4BytesProperty*)m_pProperties[23];
    MP4BytesProperty* dstNalData = (MP4BytesProperty*)dstAtom->GetProperty(23);

    uint32_t nalDataSize = 0;
    uint8_t* nalDataValue = nullptr;
    srcNalData->GetValue(&nalDataValue, &nalDataSize);

    if (nalDataValue != nullptr && nalDataSize > 0) {
        uint8_t* tmp = (uint8_t*)MP4Malloc(nalDataSize);
        memcpy(tmp, nalDataValue, nalDataSize);
        dstNalData->SetValue(tmp, nalDataSize);
        MP4Free(tmp);
    }
}

///////////////////////////////////////////////////////////////////////////////

}
} // namespace mp4v2::impl
