#pragma once

#include <vector>


class BaseEffect{
public:
    virtual void Apply(std::vector<float>& signal, long long sample_rate) const = 0;

    virtual ~BaseEffect() = default;
};


class Gain final: public BaseEffect {
private:
    float coef_;
public:
    Gain(float coef);

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override;
};


class Echo final: public BaseEffect {
private:
    float delay_;
    float decay_;
public:
    Echo(float delay, float decay);

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override;
};


class Tremolo final: public BaseEffect {
private:
    float freq_;
    float depth_;
public:
    Tremolo(float freq, float depth);

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override;
};
