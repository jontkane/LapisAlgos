#pragma once
#ifndef LIDAR_PIPELINE_HPP
#define LIDAR_PIPELINE_HPP

#include"LidarStreamer.hpp"
#include"LidarStreamerFilter.hpp"

namespace lapis {

    template<template<class...> class Decorator, class... Args>
    concept DeducibleLidarDecorator = requires(
        std::unique_ptr<LidarStreamer> base,
        const std::decay_t<Args>&... args
        ) {
            { Decorator(std::move(base), args...) }
            -> std::derived_from<LidarStreamer>;
    };
    template<class Decorator, class... Args>
    concept LidarDecorator =
        std::derived_from<Decorator, LidarStreamer>
        && std::constructible_from<
        Decorator,
        std::unique_ptr<LidarStreamer>,
        const std::decay_t<Args>&...
        >;

    //this class holds a pipeline configuration for decorator LidarStreamer objects
    //it is intended to make it easier to repeatedly apply the same or similar decorators to new streams
    //decorators are applied in the order they are added to the pipeline
    class LidarPipeline {
    public:
        using FactoryStage = std::function<std::unique_ptr<LidarStreamer>(std::unique_ptr<LidarStreamer>)>;

        LidarPipeline() = default;

        //This function adds a decorator with fixed arguments to the pipeline
        //The arguments are stored by values and reused each time the decorator is applied
        //It is equivalent to running this manually:
        //std::unique_ptr<LidarStreamer> decorated = std::make_unique<Decorator>(std::move(base), args...);
        //In other words, the Decorator template is a class derived from LidarStreamer,
        //and args are the arguments passed to Decorator's constructor, other than the base streamer
        template<class Decorator, class... Args>
            requires LidarDecorator<Decorator, Args...>
        LidarPipeline& add(Args&&... args);

        //The same as the other add(), but will deduce templates for templated LidarStreamer classes such as LidarStreamerFilter
        //In practice, you use it in the same way and will never notice there's two of them
        template<template<class...> class Decorator, class... Args>
            requires DeducibleLidarDecorator<Decorator, Args...>
        LidarPipeline& add(Args&&... args);


        //This function adds a more complex decorator to the pipeline
        //It can be any callable that takes a unique_ptr<LidarStreamer> and returns a unique_ptr<LidarStreamer>
        //If you intend to use this pipeline in multiple threads, it is your responsibility to ensure that the callable is thread-safe
        //If this function returns nullptr, that is interpreted as an intentional decision to discard this stream
        //The user is encouraged to include error logging in the callable if desirable
        //This function is commonly used to add ground normalization steps, because the ground model will be extent-specific
        LidarPipeline& addFactory(FactoryStage stage);

        //Applies the decorators in this pipeline to the provided streamer, in the order they were provided
        //If any provided factory stages return nullptr, this function will return nullptr
        std::unique_ptr<LidarStreamer> apply(std::unique_ptr<LidarStreamer> base) const;

        //Applies a filter to remove noise, water, and withheld points; a common operation that most streams will want
        LidarPipeline& addNoiseWaterWithheldFilter();

    private:
        std::vector<FactoryStage> _stages;
    };


    template<class Decorator, class... Args>
        requires LidarDecorator<Decorator, Args...>
    inline LidarPipeline& LidarPipeline::add(Args&&... args)
    {
        return addFactory(
            [...params = std::forward<Args>(args)]
            (std::unique_ptr<LidarStreamer> base) {
                return std::make_unique<Decorator>(std::move(base), params...);
            }
        );
    }
    template<template<class...> class Decorator, class... Args>
        requires DeducibleLidarDecorator<Decorator, Args...>
    inline LidarPipeline& LidarPipeline::add(Args&&... args)
    {
        return addFactory(
            [...params = std::forward<Args>(args)]
            (std::unique_ptr<LidarStreamer> base) {
                return std::unique_ptr<LidarStreamer>(
                    new Decorator(std::move(base), params...)
                );
            }
        );
    }
}

#endif