      private var ffTop:Number = NaN;

      private function ffCall(param1:String, param2:int = 0, param3:int = 0) : String
      {
         var _loc4_:* = ExternalInterface.call("FusionFixMenu",param1,param2,param3);
         return _loc4_ == null ? "" : String(_loc4_);
      }

      // The Plugins category's page is shown in the settings list
      private function ffOpen() : Boolean
      {
         return this.categoryOpened && this.current_CID == 4 && this.entry_details_mc != null;
      }

      // Rows from the fix: kind (o opens a page, v value, p value that accept applies, a action), enabled, label,
      // help, value, the value left of it, the one right of it
      private function ffRows() : Vector.<ButtonData>
      {
         var _loc1_:Vector.<ButtonData> = new Vector.<ButtonData>(0);
         var _loc2_:Array = this.ffCall("rows").split("\n");
         var _loc3_:int = 0;
         var _loc4_:Array = null;
         var _loc5_:Object = null;
         while(_loc3_ < _loc2_.length)
         {
            _loc4_ = String(_loc2_[_loc3_]).split("\t");
            if(_loc4_.length >= 7)
            {
               _loc5_ = {"desc":_loc4_[3]};
               if(_loc4_[1] != "1")
               {
                  _loc5_.optionLocked = true;
               }
               if(_loc4_[0] == "v" || _loc4_[0] == "p")
               {
                  _loc5_.type = "int";
                  _loc5_.settings = [_loc4_[5],_loc4_[4],_loc4_[6]];
                  _loc5_.initial = 1;
                  _loc5_.setter = this.ffChange;
                  _loc5_.ffAccept = _loc4_[0] == "p";
               }
               else
               {
                  _loc5_.type = "button";
                  _loc5_.buttonAction = this.ffAccept;
               }
               _loc1_.push(new ButtonData(_loc1_.length,_loc4_[2],_loc5_));
            }
            _loc3_ = _loc3_ + 1;
         }
         return _loc1_;
      }

      // After the list was built: its scroll bar when the rows don't fit, the game's reset key for the plugin
      private function ffAfter() : void
      {
         var _loc1_:* = this.entry_details_mc;
         _loc1_.scrollbar_mc.visible = _loc1_.ButtonTypes.length * 48 > _loc1_.menu_mask_mc.height;
         _loc1_.ResetFunction = this.ffCall("resettable") == "1" ? this.ffResetKey : null;
         if(_loc1_.scrollbar_mc.visible)
         {
            _loc1_.ClampScroll();
         }
      }

      private function ffRefresh(param1:Boolean) : void
      {
         var _loc2_:* = this.entry_details_mc;
         var _loc3_:Number = _loc2_.menu_container_mc.y;
         _loc2_.ButtonTypes = this.ffRows();
         if(_loc2_.ButtonTypes.length == 0)
         {
            return;
         }
         _loc2_.currentIndex = Math.min(_loc2_.currentIndex,_loc2_.ButtonTypes.length - 1);
         if(!param1)
         {
            _loc2_.menu_container_mc.y = this.ffTop;
         }
         _loc2_.RefreshData();
         if(param1)
         {
            _loc2_.menu_container_mc.y = _loc3_;
         }
         this.ffAfter();
         if(!param1)
         {
            _loc2_.UpdateScrollAfterSelection();
         }
      }

      private function ffChange(param1:*) : *
      {
         this.ffCall("change",this.entry_details_mc.currentIndex,int(param1) == 0 ? -1 : 1);
         this.ffRefresh(true);
      }

      private function ffAccept() : *
      {
         var _loc1_:* = this.entry_details_mc;
         var _loc2_:Array = this.ffCall("accept",_loc1_.currentIndex).split("\t");
         if(_loc2_[0] == "enter")
         {
            menu_parent.AddBreadCrumb(_loc2_[1]);
            _loc1_.currentIndex = 0;
            this.ffRefresh(false);
         }
         else if(_loc2_[0] == "reset")
         {
            if(!_loc1_.popup_open)
            {
               _loc1_.popup_open = true;
               menu_parent.OpenPopup(this,this.ffResetResponse,game.GlobalGui.DialogIndices.OPTIONS_RESET);
            }
         }
         else
         {
            this.ffRefresh(true);
         }
      }

      public function ffResetResponse(param1:String) : void
      {
         this.entry_details_mc["popup_open"] = false;
         if(param1 == "a")
         {
            this.ffCall("reset");
         }
         this.ffRefresh(true);
      }

      // The game's reset key (X): the list asks its question, then resets and builds itself again
      private function ffResetKey() : *
      {
         this.ffCall("reset");
         this.entry_details_mc["ButtonTypes"] = this.ffRows();
      }

      // Accept on a preset row applies it; the list handles the other rows
      private function ffSelect() : Boolean
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open || _loc1_.ButtonTypes.length == 0)
         {
            return false;
         }
         var _loc2_:Object = _loc1_.ButtonTypes[_loc1_.currentIndex].data;
         if(_loc2_.ffAccept != true)
         {
            return false;
         }
         if(_loc1_.Menu[_loc1_.currentIndex].enabled)
         {
            menu_parent.PlaySound(SoundIDs.SELECT);
            this.ffAccept();
         }
         else
         {
            menu_parent.PlaySound(SoundIDs.ERROR);
         }
         return true;
      }

      // Back goes up one page inside the plugins; on the plugins list it leaves the category as the game does
      private function ffBack() : Boolean
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open || menu_parent.inMotion)
         {
            return true;
         }
         var _loc2_:Array = this.ffCall("back").split("\t");
         if(_loc2_[0] != "up")
         {
            return false;
         }
         menu_parent.PlaySound(SoundIDs.BACK);
         menu_parent.RemoveBreadCrumb(_loc2_[1]);
         _loc1_.currentIndex = int(_loc2_[2]);
         this.ffRefresh(false);
         return true;
      }

      // The wheel moves the list by one row a notch; the selection stays on a shown row
      private function ffWheel(param1:int) : void
      {
         var _loc2_:* = this.entry_details_mc;
         if(!_loc2_.scrollbar_mc.visible || _loc2_.Menu.length == 0)
         {
            return;
         }
         _loc2_.ignoreMouseActivity = true;
         _loc2_.menu_container_mc.y = _loc2_.menu_container_mc.y + param1 * 48;
         _loc2_.ClampScroll();
         var _loc3_:int = int(_loc2_.currentIndex);
         var _loc4_:Rectangle = _loc2_.Menu[_loc3_].getRect(_loc2_);
         while(_loc4_.top < _loc2_.menu_mask_mc.y - 1 && _loc3_ < _loc2_.Menu.length - 1)
         {
            _loc3_ = _loc3_ + 1;
            _loc4_ = _loc2_.Menu[_loc3_].getRect(_loc2_);
         }
         while(_loc4_.bottom > 356 && _loc3_ > 0)
         {
            _loc3_ = _loc3_ - 1;
            _loc4_ = _loc2_.Menu[_loc3_].getRect(_loc2_);
         }
         if(_loc3_ != _loc2_.currentIndex)
         {
            var _loc5_:Number = _loc2_.menu_container_mc.y;
            _loc2_.Highlight(_loc3_);
            _loc2_.menu_container_mc.y = _loc5_;
            _loc2_.UpdateScrollBar();
         }
      }

      // Shoulders and Page Up/Down (from the fix): a page of rows; Home/End: the first and the last row
      private function ffPage(param1:int) : void
      {
         var _loc2_:* = this.entry_details_mc;
         if(_loc2_.Menu.length == 0 || _loc2_.popup_open)
         {
            return;
         }
         var _loc3_:int = int(_loc2_.currentIndex);
         var _loc4_:int = Math.max(1,int(Math.floor(_loc2_.menu_mask_mc.height / 48)) - 1);
         if(param1 == -2)
         {
            _loc3_ = 0;
         }
         else if(param1 == 2)
         {
            _loc3_ = _loc2_.Menu.length - 1;
         }
         else
         {
            _loc3_ = _loc3_ + param1 * _loc4_;
         }
         _loc3_ = Math.max(0,Math.min(_loc2_.Menu.length - 1,_loc3_));
         if(_loc3_ != _loc2_.currentIndex)
         {
            menu_parent.PlaySound(_loc3_ < _loc2_.currentIndex ? SoundIDs.SCROLL_UP : SoundIDs.SCROLL_DOWN);
            _loc2_.ignoreMouseActivity = true;
            _loc2_.Highlight(_loc3_);
         }
      }

      private function ffFrame(param1:Event) : void
      {
         this.ffUpdate();
      }

      // Settings changed elsewhere (an editor, a preset) show at once
      private function ffUpdate() : void
      {
         if(this.ffOpen())
         {
            var _loc1_:String = this.ffCall("key");
            if(_loc1_ != "")
            {
               this.ffPage(int(_loc1_));
            }
         }
         if(this.current_CID == 4 && this.entry_details_mc != null && this.entry_details_mc.visible && this.ffCall("changed") == "1")
         {
            if(!this.entry_details_mc["popup_open"])
            {
               this.ffRefresh(true);
            }
         }
      }

