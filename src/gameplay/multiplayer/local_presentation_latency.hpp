#pragma once

#include "local_presentation_executor.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <ostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace halo2 {

// Opt-in diagnostic for a local display and its following command. The
// command owner reads both timelines only after the executor has joined.
// Buffer integer samples so file formatting and writes stay out of a frame.
class LocalPresentationLatency {
    using Intervals=LocalPreparationIntervals;
    using Time=Intervals::Time;
    using Word=std::uint64_t;
public:
    static constexpr std::string_view columns=
        "host_frame\thost_tick_begin\thost_tick_end\tdisplay_begin_ns\t"
        "released_ns\tsubmit_ns\tdraw_end_ns\tdisplay_end_ns\t"
        "joined_ns\tcommand_begin_ns\taudio_end_ns\tfeedback_end_ns\t"
        "command_ready_ns\tcommand_end_ns\tpre_display_steps\tpre_display_step_ns\t"
        "post_ready_steps\tpost_ready_step_ns\tpost_ready_exposed_ns\tprepare_overlap_ns\t"
        "draw_overlap_ns\tsample_jobs\tsample_compute_ns\tsample_wait_ns\t"
        "sample_overlap_ns\tsample_retries\tcamera_jobs\tworker_jobs\t"
        "camera_batch_ns\tcamera_wait_ns\tcamera_compute_ns\tscene_camera_batches\t"
        "scene_camera_jobs\tscene_camera_retries\tscene_camera_overlap_ns";
    static constexpr auto width=1u+std::count(columns.begin(),columns.end(),'\t');
private:
    Time origin_{},joined_{};
    std::vector<std::array<Word,width>> rows_;
public:
    LocalPresentationLatency(){rows_.reserve(4096);}

    void record(Word frame,Word tick_begin,Word tick_end,const Intervals& p) {
        if(tick_end<tick_begin || p.display_stepped!=(tick_begin!=tick_end) ||
           p.begin==Time{} || p.begin<joined_ || p.released<p.begin || p.submit<p.released ||
           p.finished<p.submit || p.display_end<p.finished || p.joined<p.display_end ||
           p.command_begin<p.released || p.audio_end<p.command_begin || p.feedback_end<p.audio_end ||
           p.command_ready<p.feedback_end || p.command_end<p.command_ready || p.joined<p.command_end)
            throw std::logic_error("Unordered local frame latency endpoints");
        if(rows_.empty())origin_=p.begin;
        const auto ns=Intervals::ns;
        const auto stamp=[&](Time t) {return ns(origin_,t);};

        Word pre{},pre_ns{},post{},post_ns{},exposed{},prepare_overlap{},draw_overlap{};
        auto previous=joined_;
        for(const auto& [start,stop]:p.steps) {
            if(start<previous || stop<start || (stop>p.begin && start<p.command_ready) || stop>p.command_end)
                throw std::logic_error("Unordered local frame latency steps");
            previous=stop;
            if(start<p.command_ready) {
                ++pre;
                pre_ns+=ns(start,stop);
            } else {
                ++post;
                post_ns+=ns(start,stop);
                exposed+=ns(std::max(start,p.display_end),stop);
                prepare_overlap+=ns(start,std::min(stop,p.submit));
                draw_overlap+=ns(std::max(start,p.submit),std::min(stop,p.finished));
            }
        }
        const auto values=std::to_array<Word>({
            frame,tick_begin,tick_end,stamp(p.begin),stamp(p.released),stamp(p.submit),stamp(p.finished),
            stamp(p.display_end),stamp(p.joined),stamp(p.command_begin),stamp(p.audio_end),stamp(p.feedback_end),
            stamp(p.command_ready),stamp(p.command_end),pre,pre_ns,post,post_ns,exposed,prepare_overlap,draw_overlap,
            p.sample.jobs,p.sample.compute_ns,p.sample.wait_ns,p.sample.overlap_ns,p.sample.retries,
            p.jobs.jobs,p.jobs.remote,p.jobs.batch_ns,p.jobs.wait_ns,p.jobs.compute_ns,
            p.jobs.scene_batches,p.jobs.scene_jobs,p.jobs.scene_retries,p.jobs.scene_overlap_ns
        });
        rows_.push_back(values);
        joined_=p.joined;
    }

    void write(std::ostream& out) const {
        out<<columns<<'\n';
        for(const auto& row:rows_) {
            out<<row.front();
            for(std::size_t i=1;i<row.size();++i)out<<'\t'<<row[i];
            out<<'\n';
        }
        if(!out)throw std::runtime_error("Could not write local frame timings");
    }
};
} // namespace halo2
