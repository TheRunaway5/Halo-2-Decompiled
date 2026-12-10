#include "halo2/mcc_mono_distortion_definition.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>

namespace halo2::tu15_mono_parameter_conversion {
namespace {
using Definitions=MccSoundEffectDefinitions;
constexpr std::array<float,7> minimum{0,0,-30,0.001f,0,-30,0.001f};
constexpr std::array<float,7> maximum{1,20000,30,30,20000,30,30};
bool finite(std::uint32_t bits){return (bits&0x7fffffff)<0x7f800000;}
std::uint32_t ordered(std::uint32_t bits){
    // Finite IEEE floats, with both zero signs comparing equal. This keeps
    // metadata admission independent of the host caller's DAZ/FTZ mode.
    if(!(bits&0x7fffffff))bits=0;
    return bits&0x80000000?~bits:bits|0x80000000;
}
bool mono(const Definitions::Name& name){return name.text&&*name.text=="sfx_mono_distortion";}
std::uint32_t bounded_parameter(std::uint32_t bits,const Definitions::Component& parameter){
    // 228F01 compares the lower bound first, then the upper bound. Infinities
    // take the selected authored bound, and ordered zeros retain their sign.
    if(!finite(bits)&&(bits&0x7fffffff)!=0x7f800000)
        throw FormatError("NaN MCC mono input is unresolved");
    const auto value=ordered(bits);
    if(value<ordered(parameter.minimum_bits))return parameter.minimum_bits;
    if(value>ordered(parameter.maximum_bits))return parameter.maximum_bits;
    return bits;
}
void validate(const Definitions::Template& item){
    if(!mono(item.input)||item.components.size()!=7||!(Bytes(item.raw.bytes).u32(8)&1))
        throw FormatError("Unproved MCC mono-distortion template layout");
    for(std::size_t i=0;i<7;++i){
        const auto& p=item.components[i];
        const auto low=ordered(p.minimum_bits),high=ordered(p.maximum_bits);
        if(p.value_type!=1||!finite(p.default_bits)||!finite(p.minimum_bits)||!finite(p.maximum_bits)||
            low>high||low<ordered(std::bit_cast<std::uint32_t>(minimum[i]))||
            high>ordered(std::bit_cast<std::uint32_t>(maximum[i])))
            throw FormatError("Unproved MCC mono-distortion parameter type/bounds");
    }
}
}
CompiledMonoDefinition::CompiledMonoDefinition(std::shared_ptr<const Definitions> bank,TagHandle id,
    const Definitions::Template* item):definitions_(std::move(bank)),identity_(id),template_(item){}
std::shared_ptr<const CompiledMonoDefinition> CompiledMonoDefinition::compile(
    std::shared_ptr<const Definitions> bank,TagHandle identity){
    if(!bank)throw FormatError("Mono-distortion conversion needs retained MCC definitions");
    const auto& effect=bank->effect_template(identity);
    if(!effect.additional_inputs.empty())throw FormatError("Additional MCC mono inputs are unresolved");
    const Definitions::Template* selected=nullptr;
    for(const auto& platform:effect.platforms)if(mono(platform.input))for(const auto& item:platform.templates)if(mono(item.input)){
        if(selected)throw FormatError("Ambiguous resolved MCC mono-distortion definition");
        validate(item);selected=&item;
    }
    if(!selected)throw FormatError("MCC definition is not the proved mono-distortion algorithm");
    return std::shared_ptr<const CompiledMonoDefinition>(new CompiledMonoDefinition(std::move(bank),identity,selected));
}
ConvertedMonoParameters CompiledMonoDefinition::defaults(FpMode mode)const{return convert(nullptr,mode);}
ConvertedMonoParameters CompiledMonoDefinition::instance(const Definitions::Instance& value,
    std::optional<std::size_t> override_index,FpMode mode)const{return convert(select_override(value,override_index),mode);}
ConvertedMonoParameters CompiledMonoDefinition::instance_with_functions(const Definitions::Instance& value,
    std::optional<std::size_t> override_index,FpMode mode,const FunctionContext& context)const{
    if(context.fp.loaded_x87_control!=static_cast<std::uint16_t>(mode)||context.fp.mxcsr!=0x1f80)
        throw FormatError("Function and mono conversion require the same explicit proved FP context");
    return convert(select_override(value,override_index),mode,&context);
}
ConvertedMonoParameters CompiledMonoDefinition::classic_spatial_radio(
    const Definitions::ClassicRadioMonoOverride& profile,float spatial_gain,FpMode mode)const{
    const auto& function=profile.function;
    const auto& words=function.curve_words;
    if(profile.component_mask!=1 || profile.parameter_mask!=0x71 ||
        profile.sources!=std::array<std::uint8_t,4>{1,0,2,4} || function.input!=3 ||
        function.range_input!=0 || (words[0]&0xffffu)!=7)
        throw FormatError("Unexpected Classic spatial radio override");
    const tu15_effect_function::CubicParameterValues curve{function.input,function.range_input,
        function.time_period_bits,words[1],words[2],0,{{{words[13],words[14],words[15],words[16]}, {}}}};
    const tu15_effect_function::Inputs inputs{{0,0,0,std::bit_cast<std::uint32_t>(spatial_gain),0,0,0}};
    const auto evaluated=tu15_effect_function::evaluate_cubic_unbounded_values(curve,inputs,-1,nullptr,
        {static_cast<std::uint16_t>(mode),0x1f80});
    const auto& components=template_->components;
    std::array values{evaluated.value_bits,components[1].default_bits,components[2].default_bits,
        components[3].default_bits,profile.constants[0],profile.constants[1],profile.constants[2]};
    for(std::size_t i=0;i<values.size();++i)values[i]=bounded_parameter(values[i],components[i]);
    return {values,convert_bounded_values(values,mode),shared_from_this()};
}
const Definitions::ComponentOverride* CompiledMonoDefinition::select_override(const Definitions::Instance& value,
    std::optional<std::size_t> override_index)const{
    bool owned=false;
    for(const auto& collection:definitions_->collections())for(const auto& effect:collection.effects)
        for(const auto& candidate:effect.instances)if(&candidate==&value)owned=true;
    if(!owned||value.effect_template.group!=TagGroup{"<fx>"}||value.effect_template.handle!=identity_)
        throw FormatError("MCC mono instance is not owned by this exact retained definition bank");
    const Definitions::ComponentOverride* selected=nullptr;
    if(override_index){
        if(*override_index>=value.override_records.size())throw FormatError("MCC mono override index is absent");
        const auto& root=value.override_records[*override_index];
        if(root.component_mask&1){
            if(root.components.empty())throw FormatError("Selected MCC mono override component is absent");
            selected=&root.components[0];
        }
    }
    return selected;
}
ConvertedMonoParameters CompiledMonoDefinition::convert(const Definitions::ComponentOverride* override,FpMode mode,const FunctionContext* context)const{
    std::array<std::uint32_t,7> values{};std::size_t source_index=0;
    for(std::size_t i=0;i<7;++i){
        const auto& p=template_->components[i];auto bits=p.default_bits;
        if(override&&(override->parameter_mask&(1u<<i))){
            if(source_index>=override->sources.size())throw FormatError("Selected MCC mono parameter source is absent");
            const auto source=override->sources[source_index++].bits;
            // Original MOVSX/SAR consumes a signed byte index. Negative
            // source indices have no proved native metadata owner.
            if(source&0x80)throw FormatError("Negative MCC mono parameter source is unresolved");
            const auto index=std::size_t(source>>1);
            if(source&1){
                if(!context)throw FormatError("Selected MCC mono parameter function needs explicit source inputs");
                if(index>=override->functions.size())throw FormatError("Selected MCC mono function is absent");
                const auto function=tu15_effect_function::CompiledParameterFunction::compile(definitions_,override->functions[index]);
                bits=function->evaluate_unbounded(context->inputs,context->speaker,context->geometry?&*context->geometry:nullptr,context->fp).values.value_bits;
            }else{
                if(index>=override->constants.size())throw FormatError("Selected MCC mono constant is absent");
                bits=override->constants[index].bits;
            }
        }
        values[i]=bounded_parameter(bits,p);
    }
    const auto parameters=convert_bounded_values(values,mode);
    return {values,parameters,shared_from_this()};
}
}
