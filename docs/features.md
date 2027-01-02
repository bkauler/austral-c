<span id="1"></span>
<div id="page1-div"
style="position:relative;width:892px;height:1262px;">
# Features  

### Features:


**Linear  types**:  linear  types  allow  resources  to  be  
handled  in  a  provably-safe  manner.  Memory  can  be  
managed  safely  and  without  runtime  overhead,  
avoiding  double  free(),  use-after-free  errors,  and  
double  fetch  errors.  Other  resources  like  ﬁle  or  
database handles can also be handled safely.  

**Capabilities**:  linear  [capabilities  ](https://en.wikipedia.org/wiki/Capability-based_security)enable  ﬁne-grained  
permissioned access to low-level facilities. Third-party  
dependencies  can  be  constrained  in  what  types  of  
resources  they  can  access.  This  makes  the  language  
less vulnerable to [supply chain
attacks](https://en.wikipedia.org/wiki/Supply_chain_attack).  

**Typeclasses**:  typeclasses,  borrowed  from  Haskell,  
allow for bounded ad-hoc polymorphism.  

**Safe  Arithmetic**:  Austral  has  well-deﬁned  semantics  
for  all  arithmetic  operations  on  numeric  types.  There  
are distinct operations for trap-on-overﬂow arithmetic  
and modular arithmetic, as in Ada.  

**Algebraic Data Types**: algebraic data types, as in ML  
or Haskell, with exhaustiveness checking.  

<br>

### Anti-features:


No garbage collection.  
No destructors.  
No exceptions (and no surprise control ﬂow).  
No implicit function calls.  
No implicit type conversions.  
No global state.  
No subtyping.  
No macros.  
No reﬂection.  
No Java-style @Annotations.  
No type inference, type information ﬂows in one  direction.  
No uninitialized variables.  
No pre/post increment/decrement (x++ in C).  
No ﬁrst-class async.  
No function overloading (except through typeclasses,  
    where it is bounded).  
No arithmetic precedence.  
No variable shadowing.  

<br><br>
**Based on https://austral-lang.org/features by Fernando Borretti** 

</div>
