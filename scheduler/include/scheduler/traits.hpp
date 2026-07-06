#pragma once
 
#include <cstddef>
 
namespace NScheduler {
 
template <size_t... Is>
struct TIndexSequence {};
 
template <size_t N, size_t... Is>
struct TMakeIndexSequenceImpl : TMakeIndexSequenceImpl<N - 1, N - 1, Is...> {};
 
template <size_t... Is>
struct TMakeIndexSequenceImpl<0, Is...> {
    using Type = TIndexSequence<Is...>;
};
 
template <size_t N>
using TMakeIndexSequence = typename TMakeIndexSequenceImpl<N>::Type;
 
template <typename... Ts>
using TIndexSequenceFor = TMakeIndexSequence<sizeof...(Ts)>;
 
}  // namespace NScheduler
 